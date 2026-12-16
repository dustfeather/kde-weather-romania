# SPDX-FileCopyrightText: 2026 Catalin Teodorescu
# SPDX-License-Identifier: GPL-3.0-or-later

include(ECMAddTests)

ecm_add_test(anmdatatest.cpp
    TEST_NAME anmdatatest
    LINK_LIBRARIES anmdata Qt6::Test
)
target_compile_definitions(anmdatatest PRIVATE ANM_TEST_DATA_DIR="${CMAKE_CURRENT_SOURCE_DIR}/data")

ecm_add_test(plugintest.cpp
    TEST_NAME plugintest
    LINK_LIBRARIES Plasma::Weather::Ion KF6::CoreAddons Qt6::Test
)
target_compile_definitions(plugintest PRIVATE ANM_PLUGIN_PATH="$<TARGET_FILE:anm>")
add_dependencies(plugintest anm)
