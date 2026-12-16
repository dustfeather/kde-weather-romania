/*
    SPDX-FileCopyrightText: 2026 Catalin Teodorescu
    SPDX-License-Identifier: GPL-3.0-or-later
*/

#pragma once

#include <ion.h>

#include <QJsonDocument>
#include <QUrl>

#include <forecast.h>
#include <locations.h>

#include <functional>
#include <memory>
#include <optional>

#include "anmdata.h"

/*!
 * Weather ion for the Romanian National Meteorological Administration (ANM).
 *
 * Current conditions come from the hourly station feed. The 5-day forecast
 * comes from the nearest of the cities ANM publishes a forecast for.
 *
 * placeInfo is the ANM station name, exactly as the station feed spells it.
 */
class AnmIon : public Ion
{
    Q_OBJECT

public:
    explicit AnmIon(QObject *parent, const QVariantList &args);
    ~AnmIon() override;

    void findPlaces(std::shared_ptr<QPromise<std::shared_ptr<Locations>>> promise, const QString &searchString) override;
    void fetchForecast(std::shared_ptr<QPromise<std::shared_ptr<Forecast>>> promise, const QString &placeInfo) override;

private:
    using JsonCallback = std::function<void(const std::optional<QJsonDocument> &)>;

    void requestJson(const QUrl &url, const JsonCallback &callback);
    [[nodiscard]] std::shared_ptr<Forecast> buildForecast(const Anm::StationData &data, const Anm::CityForecast *cityForecast) const;
};
