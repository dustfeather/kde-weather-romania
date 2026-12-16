/*
    SPDX-FileCopyrightText: 2026 Catalin Teodorescu
    SPDX-License-Identifier: GPL-3.0-or-later
*/

#include <forecast.h>
#include <ion.h>
#include <locations.h>

#include <KPluginFactory>
#include <KPluginMetaData>

#include <QEventLoop>
#include <QFutureWatcher>
#include <QTest>
#include <QTimer>

using namespace Qt::StringLiterals;

namespace
{
// Waits for a promise the ion fulfils asynchronously.
template<typename T>
T await(const std::shared_ptr<QPromise<T>> &promise, const std::function<void()> &start)
{
    QFutureWatcher<T> watcher;
    QEventLoop loop;
    QObject::connect(&watcher, &QFutureWatcherBase::finished, &loop, &QEventLoop::quit);
    QTimer::singleShot(30000, &loop, &QEventLoop::quit);
    watcher.setFuture(promise->future());
    start();
    if (!watcher.isFinished()) {
        loop.exec();
    }
    return watcher.isFinished() && watcher.future().resultCount() > 0 ? watcher.future().result() : T();
}
} // namespace

class PluginTest : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    void initTestCase();
    void hasProviderMetadata();
    void liveSearchAndForecast();

private:
    KPluginMetaData m_metaData;
    Ion *m_ion = nullptr;
};

void PluginTest::initTestCase()
{
    m_metaData = KPluginMetaData(QStringLiteral(ANM_PLUGIN_PATH));
    QVERIFY2(m_metaData.isValid(), ANM_PLUGIN_PATH);
    auto result = KPluginFactory::instantiatePlugin<Ion>(m_metaData, this);
    QVERIFY2(result, qPrintable(result.errorText));
    m_ion = result.plugin;
}

void PluginTest::hasProviderMetadata()
{
    QCOMPARE(m_metaData.pluginId(), u"anm"_s);
    QVERIFY(!m_metaData.name().isEmpty());
    // The widget hides providers with a negative quality.
    QVERIFY(m_metaData.value(u"Quality"_s, -1) >= 0);
}

void PluginTest::liveSearchAndForecast()
{
    if (qEnvironmentVariableIntValue("ANM_LIVE_TESTS") != 1) {
        QSKIP("set ANM_LIVE_TESTS=1 to query meteoromania.ro");
    }

    auto locationPromise = std::make_shared<QPromise<std::shared_ptr<Locations>>>();
    const auto locations = await(locationPromise, [&] {
        m_ion->findPlaces(locationPromise, u"baneasa"_s);
    });
    QVERIFY(locations);
    QVERIFY(!locations->isError());
    QCOMPARE(locations->rowCount(), 1);
    const QString placeInfo = locations->index(0).data(Locations::PlaceInfo).toString();
    QCOMPARE(placeInfo, u"BUCURESTI BANEASA"_s);

    auto forecastPromise = std::make_shared<QPromise<std::shared_ptr<Forecast>>>();
    const auto forecast = await(forecastPromise, [&] {
        m_ion->fetchForecast(forecastPromise, placeInfo);
    });
    QVERIFY(forecast);
    QVERIFY(!forecast->isError());
    QCOMPARE(forecast->station().value<Station>().place().toString(), u"Bucuresti Baneasa"_s);
    QVERIFY(forecast->metaData().value<MetaData>().credit().contains(u"Bucuresti"_s));
    QVERIFY(forecast->lastObservation().isValid());
    QVERIFY(forecast->futureDays());
    QVERIFY(forecast->futureDays()->rowCount() > 0);
}

QTEST_GUILESS_MAIN(PluginTest)

#include "plugintest.moc"
