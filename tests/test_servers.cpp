// SPDX-License-Identifier: MIT
// Tests for reading server lists and building ssh command lines (no Qt Test needed).
#include "../src/servers.h"

#include <QDir>
#include <QTemporaryDir>
#include <cstdio>

static int failures = 0;
#define CHECK(cond) do { if (!(cond)) { std::fprintf(stderr, "FAIL line %d: %s\n", __LINE__, #cond); ++failures; } } while (0)

int main()
{
    const auto ssh = Servers::parseSshConfig(QStringLiteral(
        "# comment\n"
        "Host web web-alias\n"
        "    HostName 10.0.0.5\n"
        "    User admin\n"
        "    Port 2222\n"
        "Host *\n"
        "    ServerAliveInterval 30\n"
        "Host nas\n"
        "  User=nhaas\n"
        "Match host foo\n"
        "  User ignored\n"));
    CHECK(ssh.size() == 3);
    CHECK(ssh[0].name == QStringLiteral("web") && ssh[0].user == QStringLiteral("admin") && ssh[0].port == 2222);
    CHECK(ssh[1].name == QStringLiteral("web-alias") && ssh[1].user == QStringLiteral("admin"));
    CHECK(ssh[2].name == QStringLiteral("nas") && ssh[2].user == QStringLiteral("nhaas") && ssh[2].port == 22);
    CHECK(ssh[2].sshArguments() == QStringList({QStringLiteral("ssh"), QStringLiteral("--"), QStringLiteral("nhaas@nas")}));
    CHECK(ssh[0].sshArguments().contains(QStringLiteral("2222")));

    const auto konsole = Servers::parseKonsoleConfig(QStringLiteral(
        "[Global plugin config]\nmanageProfile=false\n\n"
        "[Default][Pi]\nhostname=192.168.1.20\nidentifier=Pi\nport=22\nusername=pi\n\n"
        "[SSH Config][box]\nhostname=box.lan\nport=2200\n"));
    CHECK(konsole.size() == 2);
    CHECK(konsole[0].name == QStringLiteral("Pi") && konsole[0].host == QStringLiteral("192.168.1.20")
          && konsole[0].user == QStringLiteral("pi"));
    CHECK(konsole[1].name == QStringLiteral("box.lan") && konsole[1].port == 2200);

    Server mine;
    mine.name = QStringLiteral("Test");
    mine.host = QStringLiteral("192.168.1.155");
    mine.user = QStringLiteral("nhaas");
    CHECK(mine.sshArguments() == QStringList({QStringLiteral("ssh"), QStringLiteral("-p"), QStringLiteral("22"),
                                              QStringLiteral("--"), QStringLiteral("nhaas@192.168.1.155")}));
    CHECK(mine.passwordKey() == QStringLiteral("nhaas@192.168.1.155"));

    // Things that must never reach ssh's command line
    for (const char *bad : {"-oProxyCommand=evil", "host name", "a;reboot", "$(reboot)", "a`b`", "x\ny", ""}) {
        Server s = mine;
        s.host = QString::fromUtf8(bad);
        CHECK(s.sshArguments().isEmpty());
        s.host = mine.host;
        s.user = QString::fromUtf8(bad);
        if (*bad) {
            CHECK(s.sshArguments().isEmpty());
        }
    }

    QTemporaryDir dir;
    const QString path = dir.path() + QStringLiteral("/sub/servers.json");
    CHECK(Servers::saveMine(path, {mine}));
    const auto loaded = Servers::loadMine(path);
    CHECK(loaded.size() == 1 && loaded[0].host == mine.host && loaded[0].user == mine.user && loaded[0].port == 22);

    std::printf(failures ? "%d failure(s)\n" : "All server tests passed\n", failures);
    return failures ? 1 : 0;
}
