/*
    SPDX-FileCopyrightText: 2026 Catalin Teodorescu
    SPDX-License-Identifier: GPL-3.0-or-later
*/

#include "ion_anm.h"

#include "anm_debug.h"

#include <KIO/TransferJob>
#include <KLocalizedString>
#include <KPluginFactory>
#include <KUnitConversion/Converter>

#include <QLocale>
#include <QTimeZone>

using namespace Qt::StringLiterals;

K_PLUGIN_CLASS_WITH_JSON(AnmIon, "metadata.json")

namespace
{
const QUrl stationsUrl(u"https://www.meteoromania.ro/wp-json/meteoapi/v2/starea-vremii"_s);
const QUrl forecastUrl(u"https://www.meteoromania.ro/wp-json/meteoapi/v2/prognoza-orase"_s);
const QString creditUrl = u"https://www.meteoromania.ro/"_s;
} // namespace

AnmIon::AnmIon(QObject *parent, const QVariantList &args)
    : Ion(parent)
{
    Q_UNUSED(args);
}

AnmIon::~AnmIon() = default;

void AnmIon::requestJson(const QUrl &url, const JsonCallback &callback)
{
    qCDebug(WEATHER::ION::ANM) << "Requesting" << url;

    auto buffer = std::make_shared<QByteArray>();
    KIO::TransferJob *job = KIO::get(url, KIO::Reload, KIO::HideProgressInfo);
    job->addMetaData(u"cookies"_s, u"none"_s);

    connect(job, &KIO::TransferJob::data, this, [buffer](KIO::Job *, const QByteArray &data) {
        buffer->append(data);
    });
    connect(job, &KJob::result, this, [buffer, callback, url](KJob *job) {
        if (job->error()) {
            qCWarning(WEATHER::ION::ANM) << "Request failed:" << url << job->errorString();
            callback(std::nullopt);
            return;
        }
        QJsonParseError parseError;
        const QJsonDocument doc = QJsonDocument::fromJson(*buffer, &parseError);
        if (parseError.error != QJsonParseError::NoError) {
            qCWarning(WEATHER::ION::ANM) << "Invalid JSON from" << url << parseError.errorString();
            callback(std::nullopt);
            return;
        }
        callback(doc);
    });
}

void AnmIon::findPlaces(std::shared_ptr<QPromise<std::shared_ptr<Locations>>> promise, const QString &searchString)
{
    promise->start();
    if (promise->isCanceled()) {
        promise->finish();
        return;
    }

    const QString needle = Anm::normalizedKey(searchString);

    requestJson(stationsUrl, [promise, needle](const std::optional<QJsonDocument> &doc) {
        auto locations = std::make_shared<Locations>();

        if (!doc) {
            locations->setError();
        } else if (!promise->isCanceled()) {
            const QList<Anm::StationData> stations = Anm::parseStations(*doc);
            for (const Anm::StationData &station : stations) {
                if (!needle.isEmpty() && !Anm::normalizedKey(station.name).contains(needle)) {
                    continue;
                }
                Location location;
                location.setStation(station.name);
                location.setDisplayName(i18nc("station name, country", "%1, Romania", Anm::displayName(station.name)));
                location.setPlaceInfo(station.name);
                if (!qIsNaN(station.latitude)) {
                    location.setCoordinates(QPointF(station.latitude, station.longitude));
                }
                locations->addLocation(location);
            }
        }

        promise->addResult(locations);
        promise->finish();
    });
}

void AnmIon::fetchForecast(std::shared_ptr<QPromise<std::shared_ptr<Forecast>>> promise, const QString &placeInfo)
{
    promise->start();
    if (promise->isCanceled()) {
        promise->finish();
        return;
    }

    const QString wanted = placeInfo.trimmed();

    auto fail = [promise]() {
        auto forecast = std::make_shared<Forecast>();
        forecast->setError();
        promise->addResult(forecast);
        promise->finish();
    };

    requestJson(stationsUrl, [this, promise, wanted, fail](const std::optional<QJsonDocument> &stationsDoc) {
        if (promise->isCanceled()) {
            promise->finish();
            return;
        }
        if (!stationsDoc) {
            fail();
            return;
        }

        std::optional<Anm::StationData> match;
        const QList<Anm::StationData> stations = Anm::parseStations(*stationsDoc);
        for (const Anm::StationData &station : stations) {
            if (station.name.compare(wanted, Qt::CaseInsensitive) == 0) {
                match = station;
                break;
            }
        }
        if (!match) {
            qCWarning(WEATHER::ION::ANM) << "Station not in ANM feed:" << wanted;
            fail();
            return;
        }

        // The forecast is optional: a failed forecast request still shows the observation.
        requestJson(forecastUrl, [this, promise, station = *match](const std::optional<QJsonDocument> &forecastDoc) {
            if (promise->isCanceled()) {
                promise->finish();
                return;
            }
            QList<Anm::CityForecast> forecasts;
            if (forecastDoc) {
                forecasts = Anm::parseForecasts(*forecastDoc);
            }
            promise->addResult(buildForecast(station, Anm::nearestForecast(forecasts, station.latitude, station.longitude)));
            promise->finish();
        });
    });
}

std::shared_ptr<Forecast> AnmIon::buildForecast(const Anm::StationData &data, const Anm::CityForecast *cityForecast) const
{
    auto forecast = std::make_shared<Forecast>();

    Station station;
    station.setStation(data.name);
    station.setPlace(Anm::displayName(data.name));
    station.setCountry(i18n("Romania"));
    if (!qIsNaN(data.latitude)) {
        station.setCoordinates(data.latitude, data.longitude);
    }
    forecast->setStation(station);

    MetaData metaData;
    if (cityForecast) {
        metaData.setCredit(i18nc("credit line, %1 is a city", "Source: ANM (forecast for %1)", cityForecast->city));
    } else {
        metaData.setCredit(i18nc("credit line", "Source: ANM"));
    }
    metaData.setCreditURL(creditUrl);
    metaData.setTemperatureUnit(KUnitConversion::Celsius);
    metaData.setWindSpeedUnit(KUnitConversion::MeterPerSecond);
    metaData.setHumidityUnit(KUnitConversion::Percent);
    metaData.setPressureUnit(KUnitConversion::Millibar);
    forecast->setMetadata(metaData);

    const QDateTime observed = data.observed.isValid() ? data.observed : QDateTime::currentDateTime();
    const bool night = isNightTime(observed, data.latitude, data.longitude);
    const QString conditionText = data.phenomenon.isEmpty() ? data.cloudiness : data.phenomenon;

    LastObservation observation;
    observation.setObservationTimestamp(observed);
    if (!conditionText.isEmpty()) {
        observation.setCurrentConditions(Anm::capitalized(conditionText));
    }
    observation.setConditionIcon(getWeatherIcon(Anm::conditionFor(data.phenomenon + u' ' + data.cloudiness, night)));
    if (!qIsNaN(data.temperature)) {
        observation.setTemperature(data.temperature);
    }
    if (!qIsNaN(data.humidity)) {
        observation.setHumidity(data.humidity);
    }
    if (!qIsNaN(data.pressure)) {
        observation.setPressure(data.pressure);
    }
    switch (data.pressureTendency) {
    case Anm::PressureTendency::Rising:
        observation.setPressureTendency(i18n("Rising"));
        break;
    case Anm::PressureTendency::Falling:
        observation.setPressureTendency(i18n("Falling"));
        break;
    case Anm::PressureTendency::Steady:
        observation.setPressureTendency(i18n("Steady"));
        break;
    case Anm::PressureTendency::Unknown:
        break;
    }
    if (!qIsNaN(data.windSpeed)) {
        observation.setWindSpeed(data.windSpeed);
    }
    if (!data.windDirection.isEmpty()) {
        observation.setWindDirection(data.windDirection);
    }
    forecast->setLastObservation(observation);

    if (cityForecast && !cityForecast->days.isEmpty()) {
        const QDate today = QDateTime::currentDateTime(QTimeZone("Europe/Bucharest")).date();
        QList<FutureDayForecast> days;
        for (const Anm::DayForecast &day : cityForecast->days) {
            if (day.date < today) {
                continue;
            }
            FutureForecast daytime;
            daytime.setConditionIcon(getWeatherIcon(Anm::conditionFor(day.description, false)));
            if (!day.description.isEmpty()) {
                daytime.setCondition(day.description);
            }
            if (!qIsNaN(day.high)) {
                daytime.setHighTemp(day.high);
            }
            if (!qIsNaN(day.low)) {
                daytime.setLowTemp(day.low);
            }

            FutureDayForecast futureDay;
            futureDay.setMonthDay(day.date.day());
            futureDay.setWeekDay(day.date == today ? i18nc("Short for Today", "Today") : QLocale().dayName(day.date.dayOfWeek(), QLocale::ShortFormat));
            futureDay.setDaytime(daytime);
            days.append(futureDay);
        }
        if (!days.isEmpty()) {
            auto futureDays = std::make_shared<FutureDays>();
            futureDays->addDays(days);
            forecast->setFutureDays(futureDays);
        }
    }

    return forecast;
}

#include "ion_anm.moc"
