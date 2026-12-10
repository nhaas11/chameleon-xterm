// SPDX-License-Identifier: MIT
#include "servers.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QRegularExpression>
#include <QSaveFile>
#include <QStandardPaths>

QString Server::passwordKey() const
{
    const QString who = user.isEmpty() ? qEnvironmentVariable("USER") : user;
    return who + QLatin1Char('@') + host;
}

QStringList Server::sshArguments() const
{
    if (!Servers::safeWord(host) || (!user.isEmpty() && !Servers::safeWord(user)) || port < 1 || port > 65535) {
        return {};
    }
    QStringList args{QStringLiteral("ssh")};
    if (source != SshConfig || port != 22) {
        args << QStringLiteral("-p") << QString::number(port);
    }
    args << QStringLiteral("--") << (user.isEmpty() ? host : user + QLatin1Char('@') + host);
    return args;
}

bool Servers::safeWord(const QString &text)
{
    static const QRegularExpression bad(QStringLiteral("[\\s\\x00-\\x1f'\"`$\\\\;|&<>()]"));
    return !text.isEmpty() && !text.startsWith(QLatin1Char('-')) && !text.contains(bad) && text.size() <= 255;
}

QList<Server> Servers::parseSshConfig(const QString &text)
{
    // Host blocks: "Host a b" with HostName/User/Port lines below; wildcard patterns aren't servers
    QList<Server> result;
    QList<int> current;
    const auto lines = text.split(QLatin1Char('\n'));
    for (QString line : lines) {
        line = line.trimmed();
        if (line.isEmpty() || line.startsWith(QLatin1Char('#'))) {
            continue;
        }
        static const QRegularExpression split(QStringLiteral("^([^\\s=]+)\\s*=?\\s*(.*)$"));
        const auto match = split.match(line);
        if (!match.hasMatch()) {
            continue;
        }
        const QString key = match.captured(1).toLower();
        const QString value = match.captured(2).trimmed();
        if (key == QLatin1String("host")) {
            current.clear();
            for (const QString &alias : value.split(QRegularExpression(QStringLiteral("\\s+")), Qt::SkipEmptyParts)) {
                if (alias.contains(QLatin1Char('*')) || alias.contains(QLatin1Char('?')) || alias.startsWith(QLatin1Char('!'))) {
                    continue;
                }
                Server server;
                server.name = alias;
                server.host = alias;
                server.source = Server::SshConfig;
                current << result.size();
                result << server;
            }
        } else if (key == QLatin1String("match")) {
            current.clear();
        } else if (key == QLatin1String("user")) {
            for (int i : current) {
                result[i].user = value;
            }
        } else if (key == QLatin1String("port")) {
            for (int i : current) {
                result[i].port = value.toInt() > 0 ? value.toInt() : 22;
            }
        }
    }
    return result;
}

QList<Server> Servers::parseKonsoleConfig(const QString &text)
{
    // KConfig groups such as [Default][name] with hostname=, port=, username= keys
    QList<Server> result;
    Server server;
    bool inGroup = false;
    auto finish = [&]() {
        if (inGroup && !server.host.isEmpty()) {
            if (server.name.isEmpty()) {
                server.name = server.host;
            }
            result << server;
        }
        server = Server();
        server.source = Server::KonsoleManager;
    };
    server.source = Server::KonsoleManager;
    for (QString line : text.split(QLatin1Char('\n'))) {
        line = line.trimmed();
        if (line.startsWith(QLatin1Char('[')) && line.endsWith(QLatin1Char(']'))) {
            finish();
            inGroup = line.count(QLatin1Char('[')) >= 2;
            continue;
        }
        const int eq = line.indexOf(QLatin1Char('='));
        if (!inGroup || eq < 1) {
            continue;
        }
        const QString key = line.left(eq).trimmed().toLower();
        const QString value = line.mid(eq + 1).trimmed();
        if (key == QLatin1String("hostname")) {
            server.host = value;
        } else if (key == QLatin1String("identifier")) {
            server.name = value;
        } else if (key == QLatin1String("port")) {
            server.port = value.toInt() > 0 ? value.toInt() : 22;
        } else if (key == QLatin1String("username")) {
            server.user = value;
        }
    }
    finish();
    return result;
}

QList<Server> Servers::loadMine(const QString &path)
{
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly)) {
        return {};
    }
    QList<Server> result;
    const auto list = QJsonDocument::fromJson(file.readAll()).object().value(QStringLiteral("servers")).toArray();
    for (const auto &value : list) {
        const auto object = value.toObject();
        Server server;
        server.name = object.value(QStringLiteral("name")).toString();
        server.host = object.value(QStringLiteral("host")).toString();
        server.port = object.value(QStringLiteral("port")).toInt(22);
        server.user = object.value(QStringLiteral("user")).toString();
        if (!server.host.isEmpty()) {
            if (server.name.isEmpty()) {
                server.name = server.host;
            }
            result << server;
        }
    }
    return result;
}

bool Servers::saveMine(const QString &path, const QList<Server> &servers)
{
    QJsonArray list;
    for (const Server &server : servers) {
        list.append(QJsonObject{{QStringLiteral("name"), server.name},
                                {QStringLiteral("host"), server.host},
                                {QStringLiteral("port"), server.port},
                                {QStringLiteral("user"), server.user}});
    }
    QDir().mkpath(QFileInfo(path).absolutePath());
    QSaveFile file(path);
    if (!file.open(QIODevice::WriteOnly)) {
        return false;
    }
    file.write(QJsonDocument(QJsonObject{{QStringLiteral("servers"), list}}).toJson());
    return file.commit();
}

QString Servers::minePath()
{
    return QStandardPaths::writableLocation(QStandardPaths::GenericConfigLocation)
        + QStringLiteral("/chameleon-xterm/servers.json");
}

QString Servers::sshConfigPath()
{
    return QDir::homePath() + QStringLiteral("/.ssh/config");
}

QString Servers::konsoleConfigPath()
{
    return QStandardPaths::writableLocation(QStandardPaths::GenericConfigLocation) + QStringLiteral("/konsolesshconfig");
}
