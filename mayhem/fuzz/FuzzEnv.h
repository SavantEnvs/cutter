// Shared one-time setup for the Cutter harnesses: an offscreen QApplication with isolated
// QSettings (as test/common/TestEnv.cpp runWithoutCore + IsolatedSettings.h do upstream).
// The QApplication and the settings directory are created once and never written to by the
// fuzzed code paths, so state does not carry over between inputs.
#pragma once
#include <QApplication>
#include <QCoreApplication>
#include <QSettings>
#include <QTemporaryDir>
#include <cstdlib>

inline void cutterFuzzInit()
{
    static bool done = false;
    if (done) {
        return;
    }
    done = true;
    qputenv("QT_QPA_PLATFORM", "offscreen");
    static QTemporaryDir settingsDir;
    QCoreApplication::setOrganizationName("rizin");
    QCoreApplication::setApplicationName("cutter-fuzz");
    QSettings::setDefaultFormat(QSettings::IniFormat);
    QSettings::setPath(QSettings::IniFormat, QSettings::UserScope, settingsDir.path());
    static int argc = 1;
    static char arg0[] = "cutter-fuzz";
    static char *argv[] = { arg0, nullptr };
    static QApplication *app = new QApplication(argc, argv);
    (void)app;
}
