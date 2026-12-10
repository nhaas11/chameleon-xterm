// SPDX-License-Identifier: MIT
// The SSH servers Chameleon Xterm shows: your own list, plus hosts from ~/.ssh/config and Konsole's SSH Manager.
#pragma once

#include <QList>
#include <QString>
#include <QStringList>

struct Server {
    enum Source { Mine, SshConfig, KonsoleManager };

    QString name;       // shown in the list
    QString host;       // address, or the Host alias for ~/.ssh/config entries
    int port = 22;
    QString user;       // empty: ask (own servers) or let ssh decide (ssh config)
    Source source = Mine;

    // user@host, as ssh shows it in its password prompt (KWallet keeps saved passwords under this)
    QString passwordKey() const;
    // The ssh command line (program first), or empty when the entry isn't safe to run
    QStringList sshArguments() const;
};

namespace Servers {
// Host names and user names may not start with "-" or contain spaces or control characters
bool safeWord(const QString &text);

QList<Server> parseSshConfig(const QString &text);
QList<Server> parseKonsoleConfig(const QString &text);

QList<Server> loadMine(const QString &path);
bool saveMine(const QString &path, const QList<Server> &servers);

QString minePath();
QString sshConfigPath();
QString konsoleConfigPath();
}
