// SPDX-License-Identifier: MIT
// Chameleon Xterm: your SSH servers on the left, Konsole on the right, saved passwords filled in.
#include "mainwindow.h"

#include <QApplication>
#include <QCommandLineParser>
#include <QTimer>
#include <QIcon>
#include <QStandardPaths>

int main(int argc, char **argv)
{
    QApplication app(argc, argv);
    app.setApplicationName(QStringLiteral("Chameleon Xterm"));
    app.setApplicationVersion(QStringLiteral(CHAMELEON_XTERM_VERSION));
    app.setOrganizationName(QStringLiteral("Gumshoe.Tech"));
    app.setDesktopFileName(QStringLiteral("chameleon-xterm"));
    app.setWindowIcon(QIcon::fromTheme(QStringLiteral("chameleon-xterm"), QIcon::fromTheme(QStringLiteral("utilities-terminal"))));

    // ssh asks KDE's password helper instead of the terminal; the helper remembers passwords in KWallet.
    // The Konsole sessions started by this app inherit these settings; nothing else on the system changes.
    const QString askpass = QStandardPaths::findExecutable(QStringLiteral("ksshaskpass"));
    if (!askpass.isEmpty()) {
        qputenv("SSH_ASKPASS", askpass.toUtf8());
        qputenv("SSH_ASKPASS_REQUIRE", "force");
    }

    QCommandLineParser parser;
    parser.setApplicationDescription(QStringLiteral("Your SSH servers in a list, with Konsole and saved passwords."));
    parser.addHelpOption();
    parser.addVersionOption();
    QCommandLineOption connectOption(QStringLiteral("connect"),
                                     QStringLiteral("Connect to the server with this name in the list."),
                                     QStringLiteral("name"));
    parser.addOption(connectOption);
    parser.process(app);

    MainWindow window;
    window.show();
    for (const QString &name : parser.values(connectOption)) {
        if (!window.connectByName(name)) {
            qWarning("No server named %s in the list", qPrintable(name));
        }
    }
    // For automated tests: close the window normally after a delay
    const int quitAfter = qEnvironmentVariableIntValue("CHAMELEON_XTERM_QUIT_AFTER");
    if (quitAfter > 0) {
        QTimer::singleShot(quitAfter, &app, &QApplication::quit);
    }
    return app.exec();
}
