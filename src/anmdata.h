/*
    SPDX-FileCopyrightText: 2026 Catalin Teodorescu
    SPDX-License-Identifier: GPL-3.0-or-later
*/

#pragma once

#include <ion.h>

#include <QDate>
#include <QDateTime>
#include <QJsonDocument>
#include <QList>
#include <QString>

/*!
 * Parsing of the ANM (meteoromania.ro) JSON feeds, kept free of network and
 * Plasma state so it can be tested against saved responses.
 */
namespace Anm
{
enum class PressureTendency {
    Unknown,
    Rising,
    Falling,
    Steady,
};

struct StationData {
    QString name;
    double latitude = qQNaN();
    double longitude = qQNaN();
    QDateTime observed;
    QString cloudiness;
    QString phenomenon;
    qreal temperature = qQNaN();
    qreal humidity = qQNaN();
    qreal pressure = qQNaN();
    PressureTendency pressureTendency = PressureTendency::Unknown;
    qreal windSpeed = qQNaN();
    QString windDirection;
};

struct DayForecast {
    QDate date;
    qreal low = qQNaN();
    qreal high = qQNaN();
    QString description;
};

struct CityForecast {
    QString city;
    QList<DayForecast> days;
};

/*! Stations from the "starea-vremii" feed; entries without a name are skipped. */
QList<StationData> parseStations(const QJsonDocument &doc);

/*! City forecasts from the "prognoza-orase" feed. */
QList<CityForecast> parseForecasts(const QJsonDocument &doc);

/*! The forecast city closest to the point, or nullptr when none has known coordinates. */
const CityForecast *nearestForecast(const QList<CityForecast> &forecasts, double latitude, double longitude);

/*! Maps ANM's Romanian condition text to a weather condition. */
Ion::ConditionIcons conditionFor(const QString &text, bool night);

/*! Lowercase ASCII letters and digits only: "Rm. Vâlcea" -> "rmvalcea". */
QString normalizedKey(const QString &text);

/*! "BUCURESTI-BANEASA" -> "Bucuresti-Baneasa" */
QString displayName(const QString &stationName);

/*! First letter upper case, rest unchanged. */
QString capitalized(const QString &text);
} // namespace Anm
