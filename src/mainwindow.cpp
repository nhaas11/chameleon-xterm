// SPDX-License-Identifier: MIT
#include "mainwindow.h"
#include "linenumbers.h"

#include <KActionCollection>
#include <KParts/ReadOnlyPart>
#include <KPluginFactory>
#include <KPluginMetaData>
#include <KWallet>
#include <kde_terminal_interface.h>

#include <QApplication>
#include <QClipboard>
#include <QDateTime>
#include <QDialog>
#include <QDialogButtonBox>
#include <QFile>
#include <QFileDialog>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QInputDialog>
#include <QLabel>
#include <QLineEdit>
#include <QMenu>
#include <QMenuBar>
#include <QMimeData>
#include <QMessageBox>
#include <QPushButton>
#include <QRegularExpression>
#include <QSaveFile>
#include <QSettings>
#include <QShortcut>
#include <QStandardPaths>
#include <QSpinBox>
#include <QSplitter>
#include <QTabWidget>
#include <QTreeWidget>
#include <QVBoxLayout>

namespace {
constexpr int SourceRole = Qt::UserRole;
constexpr int IndexRole = Qt::UserRole + 1;
const QString WalletFolder = QStringLiteral("ksshaskpass");   // where ksshaskpass keeps remembered passwords

QString readFile(const QString &path)
{
    QFile file(path);
    return file.open(QIODevice::ReadOnly) ? QString::fromUtf8(file.readAll()) : QString();
}

QSettings settings()
{
    return QSettings(QStandardPaths::writableLocation(QStandardPaths::GenericConfigLocation)
                         + QStringLiteral("/chameleon-xterm/settings.conf"),
                     QSettings::IniFormat);
}

// A Konsole action by name: the part's own, or its terminal's (copy, save output, …)
QAction *partAction(KParts::ReadOnlyPart *part, const QString &name)
{
    if (QAction *action = part->actionCollection()->action(name)) {
        return action;
    }
    for (KXMLGUIClient *client : part->childClients()) {
        if (QAction *action = client->actionCollection()->action(name)) {
            return action;
        }
    }
    return nullptr;
}
}

MainWindow::MainWindow()
{
    setWindowTitle(QStringLiteral("Chameleon Xterm"));
    resize(1100, 700);

    auto *splitter = new QSplitter(this);
    setCentralWidget(splitter);

    // Left: the servers
    auto *left = new QWidget(splitter);
    auto *leftLayout = new QVBoxLayout(left);
    leftLayout->setContentsMargins(8, 8, 4, 8);
    auto *heading = new QLabel(QStringLiteral("<b>SSH servers</b>"), left);
    leftLayout->addWidget(heading);
    m_tree = new QTreeWidget(left);
    m_tree->setHeaderHidden(true);
    m_tree->setContextMenuPolicy(Qt::CustomContextMenu);
    m_tree->setToolTip(QStringLiteral("Click a server to connect. Right-click for more."));
    leftLayout->addWidget(m_tree, 1);
    auto *buttons = new QHBoxLayout();
    auto *add = new QPushButton(QIcon::fromTheme(QStringLiteral("list-add")), QStringLiteral("Add Server…"), left);
    buttons->addWidget(add);
    buttons->addStretch(1);
    leftLayout->addLayout(buttons);
    connect(add, &QPushButton::clicked, this, &MainWindow::addServer);
    connect(m_tree, &QTreeWidget::itemClicked, this, &MainWindow::itemClicked);
    connect(m_tree, &QTreeWidget::customContextMenuRequested, this, &MainWindow::showMenu);

    // Right: one Konsole per connection
    m_tabs = new QTabWidget(splitter);
    m_tabs->setTabsClosable(true);
    m_tabs->setMovable(true);
    m_tabs->setDocumentMode(true);
    connect(m_tabs, &QTabWidget::tabCloseRequested, this, [this](int index) {
        QWidget *page = m_tabs->widget(index);
        if (page == m_welcome) {
            return;
        }
        m_tabs->removeTab(index);
        page->deleteLater();   // the Konsole part inside goes with it, and ssh ends
        if (m_tabs->count() == 0) {
            m_tabs->addTab(m_welcome, QStringLiteral("Welcome"));
        }
    });

    m_welcome = new QWidget();
    auto *welcomeLayout = new QVBoxLayout(m_welcome);
    auto *welcome = new QLabel(m_welcome);
    welcome->setWordWrap(true);
    welcome->setAlignment(Qt::AlignCenter);
    welcome->setText(QStringLiteral(
        "<h2>Chameleon Xterm</h2>"
        "<p>Click a server on the left to connect. Each connection opens in its own Konsole tab.</p>"
        "<p>The first time, a password window appears: tick <b>Remember password</b> and it is kept, "
        "encrypted, in KWallet. After that, clicking the server logs you in.</p>"
        "<p>Servers from <tt>~/.ssh/config</tt> and Konsole's SSH Manager are listed too.</p>"));
    welcomeLayout->addStretch(1);
    welcomeLayout->addWidget(welcome);
    welcomeLayout->addStretch(1);
    m_tabs->addTab(m_welcome, QStringLiteral("Welcome"));

    splitter->setStretchFactor(0, 0);
    splitter->setStretchFactor(1, 1);
    splitter->setSizes({260, 840});
    connect(m_tabs, &QTabWidget::currentChanged, this, &MainWindow::updateActions);
    createMenus();
    reload();
}

void MainWindow::createMenus()
{
    QMenu *file = menuBar()->addMenu(QStringLiteral("&File"));
    QMenu *exportMenu = file->addMenu(QIcon::fromTheme(QStringLiteral("document-export")),
                                      QStringLiteral("&Export Terminal Session"));
    m_exportAll = exportMenu->addAction(QStringLiteral("&All…"), this, &MainWindow::exportAll);
    m_exportAll->setToolTip(QStringLiteral("Save everything in this tab, including what has scrolled away"));
    m_exportSelection = exportMenu->addAction(QStringLiteral("&Selected Text…"), this, &MainWindow::exportSelection);
    m_exportSelection->setToolTip(QStringLiteral("Save the text you selected with the mouse"));
    file->addSeparator();
    QAction *quit = file->addAction(QIcon::fromTheme(QStringLiteral("application-exit")), QStringLiteral("&Quit"),
                                    this, &QWidget::close);
    quit->setShortcut(QKeySequence::Quit);

    QMenu *settingsMenu = menuBar()->addMenu(QStringLiteral("&Settings"));
    m_lineNumbers = settingsMenu->addAction(QStringLiteral("Show &Line Numbers"));
    m_lineNumbers->setCheckable(true);
    m_lineNumbers->setChecked(settings().value(QStringLiteral("lineNumbers"), false).toBool());
    connect(m_lineNumbers, &QAction::toggled, this, &MainWindow::setLineNumbers);
    updateActions();
}

KParts::ReadOnlyPart *MainWindow::currentPart() const
{
    QWidget *page = m_tabs->currentWidget();
    if (!page || page == m_welcome) {
        return nullptr;
    }
    return page->findChild<KParts::ReadOnlyPart *>(QString(), Qt::FindDirectChildrenOnly);
}

void MainWindow::updateActions()
{
    if (!m_exportAll) {
        return;
    }
    const bool live = currentPart() != nullptr;
    m_exportAll->setEnabled(live);
    m_exportSelection->setEnabled(live);
}

void MainWindow::setLineNumbers(bool shown)
{
    QSettings config = settings();
    config.setValue(QStringLiteral("lineNumbers"), shown);
    for (int i = 0; i < m_tabs->count(); ++i) {
        if (auto *gutter = m_tabs->widget(i)->findChild<LineNumberGutter *>()) {
            gutter->setVisible(shown);
        }
    }
}

void MainWindow::exportAll()
{
    // Konsole's own Save Output: the whole history, as plain text or HTML
    KParts::ReadOnlyPart *part = currentPart();
    QAction *save = part ? partAction(part, QStringLiteral("file_save_as")) : nullptr;
    if (!save) {
        QMessageBox::warning(this, windowTitle(), QStringLiteral("This terminal can't export its output."));
        return;
    }
    save->trigger();
}

void MainWindow::exportSelection()
{
    KParts::ReadOnlyPart *part = currentPart();
    QAction *copy = part ? partAction(part, QStringLiteral("edit_copy")) : nullptr;
    if (!copy) {
        return;
    }
    // Konsole hands out its selection through the clipboard: copy it, then put back what was there
    QClipboard *clipboard = QApplication::clipboard();
    auto *backup = new QMimeData();
    if (const QMimeData *current = clipboard->mimeData()) {
        for (const QString &format : current->formats()) {
            backup->setData(format, current->data(format));
        }
    }
    clipboard->clear();
    copy->trigger();
    const QString text = clipboard->text();
    clipboard->setMimeData(backup);
    if (text.isEmpty()) {
        QMessageBox::information(this, windowTitle(),
            QStringLiteral("Select some text in the terminal first: drag over it with the mouse."));
        return;
    }

    const QString server = m_tabs->currentWidget()->property("server").toString();
    QString base = server;
    base.replace(QRegularExpression(QStringLiteral("[^A-Za-z0-9._-]+")), QStringLiteral("-"));
    const QString suggested = QStandardPaths::writableLocation(QStandardPaths::DocumentsLocation) + QLatin1Char('/')
        + base + QDateTime::currentDateTime().toString(QStringLiteral("-yyyy-MM-dd-HHmm")) + QStringLiteral(".txt");
    const QString path = QFileDialog::getSaveFileName(this, QStringLiteral("Export Selected Text"), suggested,
                                                      QStringLiteral("Text files (*.txt);;All files (*)"));
    if (path.isEmpty()) {
        return;
    }
    QSaveFile out(path);
    QByteArray data = text.toUtf8();
    if (!data.endsWith('\n')) {
        data += '\n';
    }
    if (!out.open(QIODevice::WriteOnly) || out.write(data) != data.size() || !out.commit()) {
        QMessageBox::warning(this, windowTitle(), QStringLiteral("Couldn't save %1.").arg(path));
    }
}

MainWindow::~MainWindow()
{
    // The tabs are torn down after this: their "connection closed" handlers must not run any more
    m_closing = true;
    for (const auto &part : std::as_const(m_parts)) {
        if (part) {
            disconnect(part, nullptr, this, nullptr);
        }
    }
}

void MainWindow::reload()
{
    m_mine = Servers::loadMine(Servers::minePath());
    m_sshConfig = Servers::parseSshConfig(readFile(Servers::sshConfigPath()));
    m_konsole = Servers::parseKonsoleConfig(readFile(Servers::konsoleConfigPath()));
    m_tree->clear();
    addGroup(QStringLiteral("My servers"), m_mine, Server::Mine)->setExpanded(true);
    if (!m_sshConfig.isEmpty()) {
        addGroup(QStringLiteral("From ~/.ssh/config"), m_sshConfig, Server::SshConfig)->setExpanded(true);
    }
    if (!m_konsole.isEmpty()) {
        addGroup(QStringLiteral("From Konsole SSH Manager"), m_konsole, Server::KonsoleManager)->setExpanded(true);
    }
}

QTreeWidgetItem *MainWindow::addGroup(const QString &title, const QList<Server> &servers, int source)
{
    auto *group = new QTreeWidgetItem(m_tree, {title});
    group->setFlags(Qt::ItemIsEnabled);
    QFont font = group->font(0);
    font.setBold(true);
    group->setFont(0, font);
    for (int i = 0; i < servers.size(); ++i) {
        const Server &server = servers[i];
        auto *item = new QTreeWidgetItem(group, {server.name});
        item->setIcon(0, QIcon::fromTheme(QStringLiteral("network-server")));
        item->setData(0, SourceRole, source);
        item->setData(0, IndexRole, i);
        QString where = server.user.isEmpty() ? server.host : server.user + QLatin1Char('@') + server.host;
        if (server.port != 22) {
            where += QStringLiteral(" (port %1)").arg(server.port);
        }
        item->setToolTip(0, where);
    }
    if (servers.isEmpty() && source == Server::Mine) {
        auto *hint = new QTreeWidgetItem(group, {QStringLiteral("Add a server with the button below")});
        hint->setFlags(Qt::NoItemFlags);
    }
    return group;
}

const Server *MainWindow::serverFor(QTreeWidgetItem *item) const
{
    if (!item || !item->data(0, SourceRole).isValid()) {
        return nullptr;
    }
    const QList<Server> *list = nullptr;
    switch (item->data(0, SourceRole).toInt()) {
    case Server::Mine: list = &m_mine; break;
    case Server::SshConfig: list = &m_sshConfig; break;
    default: list = &m_konsole; break;
    }
    const int index = item->data(0, IndexRole).toInt();
    return index >= 0 && index < list->size() ? &list->at(index) : nullptr;
}

int MainWindow::mineIndex(const Server &server) const
{
    for (int i = 0; i < m_mine.size(); ++i) {
        if (&m_mine[i] == &server) {
            return i;
        }
    }
    return -1;
}

bool MainWindow::connectByName(const QString &name)
{
    for (const QList<Server> *list : {&m_mine, &m_sshConfig, &m_konsole}) {
        for (const Server &server : *list) {
            if (server.name == name) {
                connectTo(server, false);
                return true;
            }
        }
    }
    return false;
}

void MainWindow::itemClicked(QTreeWidgetItem *item)
{
    if (const Server *server = serverFor(item)) {
        connectTo(*server, false);
    }
}

void MainWindow::showMenu(const QPoint &pos)
{
    QTreeWidgetItem *item = m_tree->itemAt(pos);
    const Server *server = serverFor(item);
    QMenu menu(this);
    if (server) {
        const Server copy = *server;
        menu.addAction(QIcon::fromTheme(QStringLiteral("utilities-terminal")), QStringLiteral("Connect"),
                       this, [this, copy] { connectTo(copy, false); });
        menu.addAction(QIcon::fromTheme(QStringLiteral("tab-new")), QStringLiteral("Connect in a New Tab"),
                       this, [this, copy] { connectTo(copy, true); });
        menu.addSeparator();
        menu.addAction(QIcon::fromTheme(QStringLiteral("edit-clear")), QStringLiteral("Forget Saved Password"),
                       this, [this, copy] { forgetPassword(copy); });
        if (server->source == Server::Mine) {
            menu.addAction(QIcon::fromTheme(QStringLiteral("document-edit")), QStringLiteral("Edit…"),
                           this, [this, server] { editServer(*server); });
            menu.addAction(QIcon::fromTheme(QStringLiteral("list-remove")), QStringLiteral("Remove"),
                           this, [this, server] { removeServer(*server); });
        }
        menu.addSeparator();
    }
    menu.addAction(QIcon::fromTheme(QStringLiteral("list-add")), QStringLiteral("Add Server…"), this, &MainWindow::addServer);
    menu.addAction(QIcon::fromTheme(QStringLiteral("view-refresh")), QStringLiteral("Reload List"), this, &MainWindow::reload);
    menu.exec(m_tree->viewport()->mapToGlobal(pos));
}

void MainWindow::connectTo(const Server &original, bool newTab)
{
    Server server = original;
    // Own servers without a user name: ask once, and keep it
    if (server.source == Server::Mine && server.user.isEmpty()) {
        bool ok = false;
        const QString user = QInputDialog::getText(this, QStringLiteral("User Name"),
            QStringLiteral("User name for %1:").arg(server.name), QLineEdit::Normal,
            qEnvironmentVariable("USER"), &ok).trimmed();
        if (!ok || user.isEmpty()) {
            return;
        }
        if (!Servers::safeWord(user)) {
            QMessageBox::warning(this, windowTitle(), QStringLiteral("That user name has characters ssh can't use."));
            return;
        }
        server.user = user;
        const int index = mineIndex(original);
        if (index >= 0) {
            m_mine[index].user = user;
            Servers::saveMine(Servers::minePath(), m_mine);
        }
    }

    const QString title = server.name;
    if (!newTab) {
        for (int i = 0; i < m_tabs->count(); ++i) {
            QWidget *open = m_tabs->widget(i);
            if (open != m_welcome && open->property("server").toString() == title) {
                // Show its tab and put the keyboard there: in the terminal, or on "connect again" if it closed
                m_tabs->setCurrentIndex(i);
                QWidget *target = open->findChild<QPushButton *>(QStringLiteral("reconnect"));
                if (!target) {
                    for (const QPointer<KParts::ReadOnlyPart> &part : std::as_const(m_parts)) {
                        if (part && part->widget() && open->isAncestorOf(part->widget())) {
                            target = part->widget();
                        }
                    }
                }
                (target ? target : open)->setFocus();
                return;
            }
        }
    }
    const QStringList args = server.sshArguments();
    if (args.isEmpty()) {
        QMessageBox::warning(this, windowTitle(), QStringLiteral("The address or user name of %1 can't be used.").arg(title));
        return;
    }

    auto result = KPluginFactory::instantiatePlugin<KParts::ReadOnlyPart>(
        KPluginMetaData(QStringLiteral("kf6/parts/konsolepart")), this);
    if (!result) {
        QMessageBox::critical(this, windowTitle(),
            QStringLiteral("Konsole's terminal component isn't installed. Install it with: sudo zypper install konsole-part"));
        return;
    }
    KParts::ReadOnlyPart *part = result.plugin;
    auto *terminal = qobject_cast<TerminalInterface *>(part);
    if (!terminal) {
        delete part;
        return;
    }
    auto *page = new QWidget();
    auto *layout = new QVBoxLayout(page);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(0);
    auto *row = new QHBoxLayout();
    row->setSpacing(0);
    auto *gutter = new LineNumberGutter(part->widget(), page);
    gutter->setVisible(m_lineNumbers && m_lineNumbers->isChecked());
    row->addWidget(gutter);
    row->addWidget(part->widget(), 1);
    layout->addLayout(row, 1);
    page->setProperty("server", title);
    part->setParent(page);   // the part is deleted with its tab

    const int welcome = m_tabs->indexOf(m_welcome);
    if (welcome >= 0) {
        m_tabs->removeTab(welcome);
    }
    const int index = m_tabs->addTab(page, QIcon::fromTheme(QStringLiteral("network-server")), title);
    m_tabs->setCurrentIndex(index);
    m_tabs->setTabToolTip(index, args.mid(1).join(QLatin1Char(' ')));

    // When ssh ends, Konsole removes its part: mark the tab, so it can be closed or reconnected
    QPointer<QWidget> guard(page);
    m_parts << QPointer<KParts::ReadOnlyPart>(part);
    connect(part, &QObject::destroyed, this, [this, guard, title] {
        if (m_closing || !guard) {
            return;
        }
        const int i = m_tabs->indexOf(guard);
        if (i < 0) {
            return;
        }
        m_tabs->setTabText(i, title + QStringLiteral(" (closed)"));
        if (auto *gutter = guard->findChild<LineNumberGutter *>()) {
            gutter->deleteLater();   // its terminal is gone
        }
        updateActions();
        auto *again = new QPushButton(QIcon::fromTheme(QStringLiteral("view-refresh")),
                                      QStringLiteral("Connection closed. Press R or click to connect again."), guard);
        again->setObjectName(QStringLiteral("reconnect"));
        guard->layout()->addWidget(again);
        if (m_tabs->currentWidget() == guard) {
            again->setFocus();
        }
        // R reconnects while this closed tab has the keyboard (the terminal that took keys is gone)
        auto *shortcut = new QShortcut(QKeySequence(Qt::Key_R), guard);
        shortcut->setContext(Qt::WidgetWithChildrenShortcut);
        connect(shortcut, &QShortcut::activated, again, &QPushButton::click);
        connect(again, &QPushButton::clicked, this, [this, guard, title] {
            const int j = m_tabs->indexOf(guard);
            for (const QList<Server> *list : {&m_mine, &m_sshConfig, &m_konsole}) {
                for (const Server &s : *list) {
                    if (s.name == title) {
                        if (j >= 0) {
                            m_tabs->removeTab(j);
                            guard->deleteLater();
                        }
                        connectTo(s, true);
                        return;
                    }
                }
            }
        });
    });
    updateActions();
    part->widget()->setFocus();
    terminal->startProgram(QStringLiteral("ssh"), args);
}

bool MainWindow::editDialog(Server &server, const QString &title)
{
    QDialog dialog(this);
    dialog.setWindowTitle(title);
    auto *form = new QFormLayout(&dialog);
    auto *name = new QLineEdit(server.name, &dialog);
    name->setPlaceholderText(QStringLiteral("Shown in the list, for example Web server"));
    auto *host = new QLineEdit(server.host, &dialog);
    host->setPlaceholderText(QStringLiteral("server.example.com or 192.168.1.10"));
    auto *port = new QSpinBox(&dialog);
    port->setRange(1, 65535);
    port->setValue(server.port);
    auto *user = new QLineEdit(server.user, &dialog);
    user->setPlaceholderText(QStringLiteral("Empty: asked when you connect"));
    form->addRow(QStringLiteral("Name:"), name);
    form->addRow(QStringLiteral("Address:"), host);
    form->addRow(QStringLiteral("Port:"), port);
    form->addRow(QStringLiteral("User name:"), user);
    auto *buttons = new QDialogButtonBox(QDialogButtonBox::Save | QDialogButtonBox::Cancel, &dialog);
    form->addRow(buttons);
    connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
    connect(buttons, &QDialogButtonBox::accepted, &dialog, [&] {
        if (!Servers::safeWord(host->text().trimmed())) {
            QMessageBox::warning(&dialog, title, QStringLiteral("Enter the server's address, without spaces."));
            return;
        }
        if (!user->text().trimmed().isEmpty() && !Servers::safeWord(user->text().trimmed())) {
            QMessageBox::warning(&dialog, title, QStringLiteral("The user name can't contain spaces or symbols like ; or $."));
            return;
        }
        dialog.accept();
    });
    if (dialog.exec() != QDialog::Accepted) {
        return false;
    }
    server.host = host->text().trimmed();
    server.name = name->text().trimmed().isEmpty() ? server.host : name->text().trimmed();
    server.port = port->value();
    server.user = user->text().trimmed();
    server.source = Server::Mine;
    return true;
}

void MainWindow::addServer()
{
    Server server;
    if (!editDialog(server, QStringLiteral("Add Server"))) {
        return;
    }
    m_mine << server;
    if (!Servers::saveMine(Servers::minePath(), m_mine)) {
        QMessageBox::warning(this, windowTitle(), QStringLiteral("Couldn't save the server list."));
    }
    reload();
}

void MainWindow::editServer(const Server &original)
{
    const int index = mineIndex(original);
    if (index < 0) {
        return;
    }
    Server server = original;
    if (!editDialog(server, QStringLiteral("Edit Server"))) {
        return;
    }
    m_mine[index] = server;
    Servers::saveMine(Servers::minePath(), m_mine);
    reload();
}

void MainWindow::removeServer(const Server &original)
{
    const int index = mineIndex(original);
    if (index < 0) {
        return;
    }
    if (QMessageBox::question(this, windowTitle(), QStringLiteral("Remove %1 from the list?").arg(original.name))
        != QMessageBox::Yes) {
        return;
    }
    m_mine.removeAt(index);
    Servers::saveMine(Servers::minePath(), m_mine);
    reload();
}

void MainWindow::forgetPassword(const Server &server)
{
    const QString key = server.passwordKey();
    KWallet::Wallet *wallet = KWallet::Wallet::openWallet(KWallet::Wallet::LocalWallet(), winId(),
                                                          KWallet::Wallet::Synchronous);
    if (!wallet) {
        QMessageBox::warning(this, windowTitle(), QStringLiteral("KWallet couldn't be opened."));
        return;
    }
    QString message;
    if (wallet->hasFolder(WalletFolder) && wallet->setFolder(WalletFolder) && wallet->hasEntry(key)) {
        wallet->removeEntry(key);
        message = QStringLiteral("The saved password for %1 is forgotten. You'll be asked next time.").arg(key);
    } else {
        message = QStringLiteral("No password is saved for %1.").arg(key);
    }
    delete wallet;
    QMessageBox::information(this, windowTitle(), message);
}
