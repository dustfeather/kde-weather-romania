# SPDX-FileCopyrightText: 2026 Catalin Teodorescu
# SPDX-License-Identifier: GPL-3.0-or-later

# Reuse the stock weather widget's catalogue, so shared strings ("Today", "Rising") come translated.
add_definitions(-DTRANSLATION_DOMAIN=\"plasma_applet_org.kde.plasma.weather\")

# Feed parsing, free of network and Plasma state: linked into the plugin and the tests.
add_library(anmdata STATIC anmdata.cpp anmdata.h)
set_target_properties(anmdata PROPERTIES POSITION_INDEPENDENT_CODE ON)
target_include_directories(anmdata PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(anmdata PUBLIC Plasma::Weather::Ion Qt6::Core)

kcoreaddons_add_plugin(anm INSTALL_NAMESPACE "plasma/weather_ions")

target_sources(anm PRIVATE
    ion_anm.cpp
    ion_anm.h
)

ecm_qt_declare_logging_category(anm
    HEADER anm_debug.h
    IDENTIFIER WEATHER::ION::ANM
    CATEGORY_NAME org.kde.weather.ion.anm
    DEFAULT_SEVERITY Info
    DESCRIPTION "Romanian National Meteorological Administration ion plugin"
)

target_link_libraries(anm PRIVATE
    anmdata
    Plasma::Weather::Ion
    KF6::KIOCore
    KF6::I18n
)
