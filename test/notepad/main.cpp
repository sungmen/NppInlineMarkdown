// SPDX-License-Identifier: GPL-3.0-or-later
// Runs the tests with a real Notepad++. On failure, the screen and state at that moment are left in the TEST_OUTPUT folder.
#include <windows.h>

#include <gtest/gtest.h>

#include <cstdio>

#include "notepad.h"

int main(int argc, char** argv) {
    testing::InitGoogleTest(&argc, argv);
    SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
    // NPP_TEST_DESKTOP is set where WebView2 needs the visible desktop.
    if (GetEnvironmentVariableW(L"NPP_TEST_DESKTOP", nullptr, 0) || !notepad::UsePrivateDesktop()) std::puts("note: running on the user's desktop");
    return RUN_ALL_TESTS();
}
