/*
    SPDX-FileCopyrightText: 2026 Catalin Teodorescu
    SPDX-License-Identifier: GPL-3.0-or-later
*/

#include "anmdata.h"

#include <QHash>
#include <QJsonArray>
#include <QJsonObject>
#include <QRegularExpression>
#include <QTimeZone>

#include <cmath>
#include <limits>

using namespace Qt::StringLiterals;

namespace
{
const QString unavailable = u"indisponibil"_s;

struct CityCoordinates {
    double latitude;
    double longitude;
};

// Cities ANM publishes a forecast for, keyed by Anm::normalizedKey(name).
// The feed carries no coordinates, so they are listed here.
const QHash<QString, CityCoordinates> &forecastCities()
{
    static const QHash<QString, CityCoordinates> cities{
        {u"arad"_s, {46.1866, 21.3123}},          {u"botosani"_s, {47.7486, 26.6694}},
        {u"bucuresti"_s, {44.4268, 26.1025}},     {u"clujnapoca"_s, {46.7712, 23.6236}},
        {u"constanta"_s, {44.1598, 28.6348}},     {u"craiova"_s, {44.3302, 23.7949}},
        {u"iasi"_s, {47.1585, 27.6014}},          {u"rmvalcea"_s, {45.0997, 24.3693}},
        {u"ramnicuvalcea"_s, {45.0997, 24.3693}}, {u"sibiu"_s, {45.7983, 24.1256}},
        {u"sulina"_s, {45.1559, 29.6533}},        {u"timisoara"_s, {45.7489, 21.2087}},
        {u"brasov"_s, {45.6427, 25.5887}},        {u"galati"_s, {45.4353, 28.0080}},
        {u"suceava"_s, {47.6514, 26.2556}},       {u"oradea"_s, {47.0465, 21.9189}},
        {u"bacau"_s, {46.5679, 26.9138}},         {u"pitesti"_s, {44.8565, 24.8692}},
        {u"ploiesti"_s, {44.9367, 26.0129}},      {u"targumures"_s, {46.5386, 24.5575}},
        {u"baiamare"_s, {47.6597, 23.5793}},      {u"drobetaturnuseverin"_s, {44.6369, 22.6597}},
        {u"tulcea"_s, {45.1716, 28.7914}},        {u"satumare"_s, {47.7900, 22.8857}},
    };
    return cities;
}

constexpr double earthRadius = 6378137.0; // WGS 84, as used by EPSG:3857

double toDegrees(double radians)
{
    return radians * 180.0 / M_PI;
}

double toRadians(double degrees)
{
    return degrees * M_PI / 180.0;
}

// Great-circle distance in km; only used to rank candidates.
double distanceKm(double lat1, double lon1, double lat2, double lon2)
{
    const double dLat = toRadians(lat2 - lat1);
    const double dLon = toRadians(lon2 - lon1);
    const double a = std::sin(dLat / 2) * std::sin(dLat / 2) + std::cos(toRadians(lat1)) * std::cos(toRadians(lat2)) * std::sin(dLon / 2) * std::sin(dLon / 2);
    return 6371.0 * 2 * std::atan2(std::sqrt(a), std::sqrt(1 - a));
}

QString cleanText(const QJsonValue &value)
{
    QString text = value.isDouble() ? QString::number(value.toDouble()) : value.toString();
    text.replace(u"&nbsp;"_s, u" "_s);
    text = text.simplified();
    return text.compare(unavailable, Qt::CaseInsensitive) == 0 ? QString() : text;
}

qreal parseNumber(const QJsonValue &value)
{
    if (value.isDouble()) {
        return value.toDouble();
    }
    bool ok = false;
    const qreal number = cleanText(value).toDouble(&ok);
    return ok ? number : qQNaN();
}

// ANM spells compass points in Romanian: V (vest) is west.
QString compassToEnglish(const QString &direction)
{
    QString english = direction.toUpper();
    english.replace(u'V', u'W');
    return english;
}
} // namespace

namespace Anm
{
QList<StationData> parseStations(const QJsonDocument &doc)
{
    static const QRegularExpression timeRx(u"(\\d{1,2})-(\\d{1,2})-(\\d{4})\\s*ora\\s*(\\d{1,2}):(\\d{2})"_s);
    static const QRegularExpression windRx(u"([\\d.]+)\\s*m/s(?:.*directia\\s*:\\s*([A-Za-z]+))?"_s);
    static const QRegularExpression pressureRx(u"([\\d.]+)\\s*mb(?:\\s*,\\s*(.+))?"_s);
    static const QTimeZone bucharest("Europe/Bucharest");

    QList<StationData> stations;
    const QJsonArray features = doc.object().value("features"_L1).toArray();
    for (const auto &featureValue : features) {
        const QJsonObject feature = featureValue.toObject();
        const QJsonObject props = feature.value("properties"_L1).toObject();

        StationData station;
        station.name = cleanText(props.value("nume"_L1));
        if (station.name.isEmpty()) {
            continue;
        }

        // Coordinates are Web Mercator (EPSG:3857) metres, sent as strings.
        const QJsonArray coords = feature.value("geometry"_L1).toObject().value("coordinates"_L1).toArray();
        if (coords.size() == 2) {
            const qreal x = parseNumber(coords.at(0));
            const qreal y = parseNumber(coords.at(1));
            if (!qIsNaN(x) && !qIsNaN(y)) {
                station.longitude = toDegrees(x / earthRadius);
                station.latitude = toDegrees(2 * std::atan(std::exp(y / earthRadius)) - M_PI / 2);
            }
        }

        const auto time = timeRx.match(cleanText(props.value("actualizat"_L1)));
        if (time.hasMatch()) {
            station.observed = QDateTime(QDate(time.captured(3).toInt(), time.captured(2).toInt(), time.captured(1).toInt()),
                                         QTime(time.captured(4).toInt(), time.captured(5).toInt()),
                                         bucharest);
        }

        station.cloudiness = cleanText(props.value("nebulozitate"_L1));
        station.phenomenon = cleanText(props.value("fenomen_e"_L1));
        station.temperature = parseNumber(props.value("tempe"_L1));
        station.humidity = parseNumber(props.value("umezeala"_L1));

        const auto pressure = pressureRx.match(cleanText(props.value("presiunetext"_L1)));
        if (pressure.hasMatch()) {
            station.pressure = pressure.captured(1).toDouble();
            const QString tendency = normalizedKey(pressure.captured(2));
            if (tendency.contains("crestere"_L1)) {
                station.pressureTendency = PressureTendency::Rising;
            } else if (tendency.contains("scadere"_L1)) {
                station.pressureTendency = PressureTendency::Falling;
            } else if (tendency.contains("station"_L1)) {
                station.pressureTendency = PressureTendency::Steady;
            }
        }

        const QString wind = cleanText(props.value("vant"_L1));
        const auto windMatch = windRx.match(wind);
        if (windMatch.hasMatch()) {
            station.windSpeed = windMatch.captured(1).toDouble();
            if (!windMatch.captured(2).isEmpty()) {
                station.windDirection = compassToEnglish(windMatch.captured(2));
            }
        } else if (normalizedKey(wind).contains("calm"_L1)) {
            station.windSpeed = 0;
        }

        stations.append(station);
    }
    return stations;
}

QList<CityForecast> parseForecasts(const QJsonDocument &doc)
{
    QList<CityForecast> forecasts;
    const QJsonValue citiesValue = doc.object().value("tara"_L1).toObject().value("localitate"_L1);
    // A single city would come back as an object, not an array (XML-to-JSON quirk).
    const QJsonArray cities = citiesValue.isArray() ? citiesValue.toArray() : QJsonArray{citiesValue};

    for (const auto &cityValue : cities) {
        const QJsonObject city = cityValue.toObject();
        CityForecast forecast;
        forecast.city = cleanText(city.value("@attributes"_L1).toObject().value("nume"_L1));
        if (forecast.city.isEmpty()) {
            continue;
        }

        const QJsonValue daysValue = city.value("prognoza"_L1);
        const QJsonArray days = daysValue.isArray() ? daysValue.toArray() : QJsonArray{daysValue};
        for (const auto &dayValue : days) {
            const QJsonObject day = dayValue.toObject();
            DayForecast dayForecast;
            dayForecast.date = QDate::fromString(day.value("@attributes"_L1).toObject().value("data"_L1).toString(), Qt::ISODate);
            if (!dayForecast.date.isValid()) {
                continue;
            }
            dayForecast.low = parseNumber(day.value("temp_min"_L1));
            dayForecast.high = parseNumber(day.value("temp_max"_L1));
            dayForecast.description = cleanText(day.value("fenomen_descriere"_L1));
            forecast.days.append(dayForecast);
        }
        forecasts.append(forecast);
    }
    return forecasts;
}

const CityForecast *nearestForecast(const QList<CityForecast> &forecasts, double latitude, double longitude)
{
    if (qIsNaN(latitude) || qIsNaN(longitude)) {
        return nullptr;
    }
    const CityForecast *nearest = nullptr;
    double best = std::numeric_limits<double>::max();
    for (const CityForecast &forecast : forecasts) {
        const auto it = forecastCities().constFind(normalizedKey(forecast.city));
        if (it == forecastCities().cend()) {
            // A city this table does not know yet: it cannot be ranked by distance.
            continue;
        }
        const double distance = distanceKm(latitude, longitude, it->latitude, it->longitude);
        if (distance < best) {
            best = distance;
            nearest = &forecast;
        }
    }
    return nearest;
}

Ion::ConditionIcons conditionFor(const QString &text, bool night)
{
    const QString t = normalizedKey(text);
    auto has = [&t](const char *word) {
        return t.contains(QLatin1String(word));
    };

    Ion::ConditionIcons icon = Ion::NotAvailable;
    if (has("oraj") || has("descarcari") || has("furtuna")) {
        icon = Ion::Thunderstorm;
    } else if (has("grindina")) {
        icon = Ion::Hail;
    } else if (has("lapovit") || ((has("ploaie") || has("ploi")) && (has("ninsoare") || has("ninsori")))) {
        icon = Ion::RainSnow;
    } else if (has("burnitacudepunere") || has("burnitacareingheata")) {
        icon = Ion::FreezingDrizzle;
    } else if (has("polei") || has("ploaiecareingheata")) {
        icon = Ion::FreezingRain;
    } else if (has("fulguieli")) {
        icon = Ion::Flurries;
    } else if (has("ninsoareslaba") || has("ninsorislabe")) {
        icon = Ion::LightSnow;
    } else if (has("ninsoare") || has("ninsori") || has("viscol") || has("transportdezapada")) {
        icon = Ion::Snow;
    } else if (has("averse") || has("aversa")) {
        icon = night ? Ion::ChanceShowersNight : Ion::Showers;
    } else if (has("ploaieslaba") || has("ploislabe") || has("burnita")) {
        icon = Ion::LightRain;
    } else if (has("ploaie") || has("ploi")) {
        icon = Ion::Rain;
    } else if (has("ceata") || has("cetos") || has("invizibil")) {
        icon = Ion::Mist;
    } else if (has("senin")) {
        icon = night ? Ion::ClearNight : Ion::ClearDay;
    } else if (has("partialnoros") || has("variabil") || has("temporarnoros")) {
        icon = night ? Ion::PartlyCloudyNight : Ion::PartlyCloudyDay;
    } else if (has("noros") || has("acoperit") || has("innorat")) {
        icon = Ion::Overcast;
    }
    return icon;
}

QString normalizedKey(const QString &text)
{
    const QString decomposed = text.normalized(QString::NormalizationForm_D).toLower();
    QString key;
    key.reserve(decomposed.size());
    for (const QChar c : decomposed) {
        if ((c >= u'a' && c <= u'z') || (c >= u'0' && c <= u'9')) {
            key.append(c);
        }
    }
    return key;
}

QString displayName(const QString &stationName)
{
    QString name = stationName.toLower();
    bool wordStart = true;
    for (QChar &c : name) {
        if (wordStart && c.isLetter()) {
            c = c.toUpper();
        }
        wordStart = !c.isLetter();
    }
    return name;
}

QString capitalized(const QString &text)
{
    if (text.isEmpty()) {
        return text;
    }
    return text.at(0).toUpper() + text.mid(1);
}

} // namespace Anm
