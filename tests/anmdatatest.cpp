/*
    SPDX-FileCopyrightText: 2026 Catalin Teodorescu
    SPDX-License-Identifier: GPL-3.0-or-later
*/

#include "anmdata.h"

#include <QFile>
#include <QTest>
#include <QTimeZone>

using namespace Qt::StringLiterals;

namespace
{
// Saved responses from 2026-12-16, 12:00 Bucharest time.
QJsonDocument fixture(const QString &name)
{
    QFile file(QStringLiteral(ANM_TEST_DATA_DIR "/") + name);
    if (!file.open(QIODevice::ReadOnly)) {
        qFatal("cannot open fixture %s", qPrintable(file.fileName()));
    }
    return QJsonDocument::fromJson(file.readAll());
}

std::optional<Anm::StationData> station(const QList<Anm::StationData> &stations, const QString &name)
{
    for (const auto &s : stations) {
        if (s.name == name) {
            return s;
        }
    }
    return std::nullopt;
}
} // namespace

class AnmDataTest : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    void parsesEveryStation();
    void parsesObservation();
    void parsesFallingPressureAndMissingPhenomenon();
    void treatsUnavailableAsMissing();
    void parsesCalmWind();
    void skipsStationsWithoutName();
    void parsesForecasts();
    void parsesSingleCityObject();
    void picksNearestForecastCity();
    void nearestForecastWithoutPosition();
    void conditionFor_data();
    void conditionFor();
    void normalizesKeys();
    void formatsDisplayNames();
};

void AnmDataTest::parsesEveryStation()
{
    const auto stations = Anm::parseStations(fixture(u"starea-vremii.json"_s));
    QCOMPARE(stations.size(), 163);
    for (const auto &s : stations) {
        QVERIFY2(s.latitude > 43.5 && s.latitude < 48.5, qPrintable(s.name));
        QVERIFY2(s.longitude > 20.0 && s.longitude < 30.0, qPrintable(s.name));
    }
}

void AnmDataTest::parsesObservation()
{
    const auto s = station(Anm::parseStations(fixture(u"starea-vremii.json"_s)), u"BUCURESTI BANEASA"_s);
    if (!s) {
        QFAIL("station missing from fixture");
    }
    QCOMPARE(s->temperature, -0.4);
    QCOMPARE(s->humidity, 92.0);
    QCOMPARE(s->pressure, 1020.4);
    // "variabila" is not a direction of change.
    QCOMPARE(s->pressureTendency, Anm::PressureTendency::Unknown);
    QCOMPARE(s->windSpeed, 3.7);
    QCOMPARE(s->windDirection, u"SW"_s);
    QCOMPARE(s->phenomenon, u"aer cetos"_s);
    QCOMPARE(s->cloudiness, u"cer acoperit"_s);
    QCOMPARE(s->observed, QDateTime(QDate(2026, 12, 16), QTime(12, 0), QTimeZone("Europe/Bucharest")));
    // Baneasa airport is at 44.50 N, 26.08 E.
    QVERIFY(qAbs(s->latitude - 44.50) < 0.02);
    QVERIFY(qAbs(s->longitude - 26.08) < 0.02);
}

void AnmDataTest::parsesFallingPressureAndMissingPhenomenon()
{
    const auto s = station(Anm::parseStations(fixture(u"starea-vremii.json"_s)), u"SULINA"_s);
    if (!s) {
        QFAIL("station missing from fixture");
    }
    QCOMPARE(s->pressureTendency, Anm::PressureTendency::Falling);
    QCOMPARE(s->windDirection, u"WSW"_s);
    QVERIFY(s->phenomenon.isEmpty());
    QCOMPARE(s->cloudiness, u"cer senin"_s);
}

void AnmDataTest::treatsUnavailableAsMissing()
{
    const auto doc = QJsonDocument::fromJson(R"({"features":[{"geometry":{"coordinates":["x","y"]},"properties":{
        "nume":"TEST","tempe":"indisponibil","umezeala":"indisponibil","presiunetext":"indisponibil",
        "vant":"indisponibil","nebulozitate":"indisponibil","fenomen_e":"indisponibil","actualizat":"indisponibil"}}]})");
    const auto stations = Anm::parseStations(doc);
    QCOMPARE(stations.size(), 1);
    const auto &s = stations.first();
    QVERIFY(qIsNaN(s.temperature));
    QVERIFY(qIsNaN(s.humidity));
    QVERIFY(qIsNaN(s.pressure));
    QVERIFY(qIsNaN(s.windSpeed));
    QVERIFY(qIsNaN(s.latitude));
    QVERIFY(s.cloudiness.isEmpty());
    QVERIFY(s.phenomenon.isEmpty());
    QVERIFY(!s.observed.isValid());
}

void AnmDataTest::parsesCalmWind()
{
    const auto doc = QJsonDocument::fromJson(R"({"features":[{"properties":{"nume":"TEST","vant":"calm","presiunetext":"1000.0 mb, in crestere"}}]})");
    const auto s = Anm::parseStations(doc).first();
    QCOMPARE(s.windSpeed, 0.0);
    QVERIFY(s.windDirection.isEmpty());
    QCOMPARE(s.pressureTendency, Anm::PressureTendency::Rising);
}

void AnmDataTest::skipsStationsWithoutName()
{
    const auto doc = QJsonDocument::fromJson(R"({"features":[{"properties":{"tempe":"1.0"}},{"properties":{"nume":"A"}}]})");
    QCOMPARE(Anm::parseStations(doc).size(), 1);
    QVERIFY(Anm::parseStations(QJsonDocument()).isEmpty());
}

void AnmDataTest::parsesForecasts()
{
    const auto forecasts = Anm::parseForecasts(fixture(u"prognoza-orase.json"_s));
    QCOMPARE(forecasts.size(), 10);
    const auto &arad = forecasts.first();
    QCOMPARE(arad.city, u"Arad"_s);
    QCOMPARE(arad.days.size(), 5);
    QCOMPARE(arad.days.first().date, QDate(2026, 12, 16));
    QCOMPARE(arad.days.first().low, -1.0);
    QCOMPARE(arad.days.first().high, 5.0);
    QCOMPARE(arad.days.first().description, u"Noros"_s);
}

void AnmDataTest::parsesSingleCityObject()
{
    // ANM converts XML to JSON, so a lone element is an object, not an array.
    const auto doc = QJsonDocument::fromJson(R"({"tara":{"localitate":{"@attributes":{"nume":"Sibiu"},
        "prognoza":{"@attributes":{"data":"2026-12-16"},"temp_min":"-3","temp_max":"4","fenomen_descriere":"Senin"}}}})");
    const auto forecasts = Anm::parseForecasts(doc);
    QCOMPARE(forecasts.size(), 1);
    QCOMPARE(forecasts.first().days.size(), 1);
    QCOMPARE(forecasts.first().days.first().high, 4.0);
}

void AnmDataTest::picksNearestForecastCity()
{
    const auto stations = Anm::parseStations(fixture(u"starea-vremii.json"_s));
    const auto forecasts = Anm::parseForecasts(fixture(u"prognoza-orase.json"_s));

    const QList<std::pair<QString, QString>> expected{
        {u"BUCURESTI BANEASA"_s, u"Bucuresti"_s},
        {u"SULINA"_s, u"Sulina"_s},
        {u"ARAD"_s, u"Arad"_s},
    };
    for (const auto &[stationName, city] : expected) {
        const auto s = station(stations, stationName);
        if (!s) {
            QFAIL(qPrintable(stationName));
        }
        const auto *nearest = Anm::nearestForecast(forecasts, s->latitude, s->longitude);
        QVERIFY(nearest);
        QCOMPARE(nearest->city, city);
    }
}

void AnmDataTest::nearestForecastWithoutPosition()
{
    const auto forecasts = Anm::parseForecasts(fixture(u"prognoza-orase.json"_s));
    QCOMPARE(Anm::nearestForecast(forecasts, qQNaN(), qQNaN()), nullptr);
    QCOMPARE(Anm::nearestForecast({}, 44.4, 26.1), nullptr);
}

void AnmDataTest::conditionFor_data()
{
    QTest::addColumn<QString>("text");
    QTest::addColumn<bool>("night");
    QTest::addColumn<int>("expected");

    QTest::newRow("clear day") << u"cer senin"_s << false << int(Ion::ClearDay);
    QTest::newRow("clear night") << u"cer senin"_s << true << int(Ion::ClearNight);
    QTest::newRow("partly cloudy") << u"cer partial noros"_s << false << int(Ion::PartlyCloudyDay);
    QTest::newRow("variable") << u"Variabil / temporar noros"_s << true << int(Ion::PartlyCloudyNight);
    QTest::newRow("overcast") << u"cer acoperit"_s << false << int(Ion::Overcast);
    QTest::newRow("cloudy") << u"Noros"_s << false << int(Ion::Overcast);
    QTest::newRow("fog beats cloud") << u"Noros cu ceata"_s << false << int(Ion::Mist);
    QTest::newRow("sky invisible") << u"cer invizibil"_s << false << int(Ion::Mist);
    QTest::newRow("rain") << u"Noros cu ploaie"_s << false << int(Ion::Rain);
    QTest::newRow("drizzle") << u"burnita"_s << false << int(Ion::LightRain);
    QTest::newRow("freezing drizzle") << u"burnita cu depunere de polei"_s << false << int(Ion::FreezingDrizzle);
    QTest::newRow("glaze") << u"polei"_s << false << int(Ion::FreezingRain);
    QTest::newRow("sleet") << u"lapovita"_s << false << int(Ion::RainSnow);
    QTest::newRow("rain and snow") << u"ploaie si ninsoare"_s << false << int(Ion::RainSnow);
    QTest::newRow("snow") << u"ninsoare cer acoperit"_s << false << int(Ion::Snow);
    QTest::newRow("drifting snow") << u"transport de zapada"_s << false << int(Ion::Snow);
    QTest::newRow("light snow") << u"ninsoare slaba"_s << false << int(Ion::LightSnow);
    QTest::newRow("showers") << u"averse de ploaie"_s << false << int(Ion::Showers);
    QTest::newRow("thunder") << u"averse, descarcari electrice"_s << false << int(Ion::Thunderstorm);
    QTest::newRow("hail") << u"grindina"_s << false << int(Ion::Hail);
    QTest::newRow("diacritics") << u"Ploaie și ninsoare"_s << false << int(Ion::RainSnow);
    QTest::newRow("unknown") << QString() << false << int(Ion::NotAvailable);
}

void AnmDataTest::conditionFor()
{
    QFETCH(QString, text);
    QFETCH(bool, night);
    QFETCH(int, expected);
    QCOMPARE(int(Anm::conditionFor(text, night)), expected);
}

void AnmDataTest::normalizesKeys()
{
    QCOMPARE(Anm::normalizedKey(u"Rm. Vâlcea"_s), u"rmvalcea"_s);
    QCOMPARE(Anm::normalizedKey(u"Cluj-Napoca"_s), u"clujnapoca"_s);
    QCOMPARE(Anm::normalizedKey(u"Constanța"_s), u"constanta"_s);
    QCOMPARE(Anm::normalizedKey(QString()), QString());
}

void AnmDataTest::formatsDisplayNames()
{
    QCOMPARE(Anm::displayName(u"BUCURESTI BANEASA"_s), u"Bucuresti Baneasa"_s);
    QCOMPARE(Anm::displayName(u"VF. OMU"_s), u"Vf. Omu"_s);
    QCOMPARE(Anm::capitalized(u"cer senin"_s), u"Cer senin"_s);
    QCOMPARE(Anm::capitalized(QString()), QString());
}

QTEST_GUILESS_MAIN(AnmDataTest)

#include "anmdatatest.moc"
