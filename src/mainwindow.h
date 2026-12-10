// SPDX-License-Identifier: MIT
#pragma once

#include "servers.h"

#include <QMainWindow>
#include <QPointer>

class QAction;
class QLabel;
class QTabWidget;
class QTreeWidget;
class QTreeWidgetItem;
namespace KParts { class ReadOnlyPart; }

class MainWindow : public QMainWindow
{
    Q_OBJECT
public:
    MainWindow();
    ~MainWindow() override;
    // Connect to a server by its name in the list; false if there's no such server
    bool connectByName(const QString &name);

private:
    void reload();
    QTreeWidgetItem *addGroup(const QString &title, const QList<Server> &servers, int source);
    const Server *serverFor(QTreeWidgetItem *item) const;
    void itemClicked(QTreeWidgetItem *item);
    void showMenu(const QPoint &pos);
    void connectTo(const Server &server, bool newTab);
    void addServer();
    void editServer(const Server &server);
    void removeServer(const Server &server);
    void forgetPassword(const Server &server);
    bool editDialog(Server &server, const QString &title);
    int mineIndex(const Server &server) const;
    void createMenus();
    KParts::ReadOnlyPart *currentPart() const;
    void updateActions();
    void setLineNumbers(bool shown);
    void exportAll();
    void exportSelection();

    QTreeWidget *m_tree = nullptr;
    QTabWidget *m_tabs = nullptr;
    QWidget *m_welcome = nullptr;
    QList<Server> m_mine, m_sshConfig, m_konsole;
    QList<QPointer<KParts::ReadOnlyPart>> m_parts;   // the open Konsole tabs
    bool m_closing = false;
    QAction *m_exportAll = nullptr;
    QAction *m_exportSelection = nullptr;
    QAction *m_lineNumbers = nullptr;
};
