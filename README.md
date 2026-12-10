# Chameleon Xterm

Part of [Chameleon Tweaks](https://github.com/nhaas11/chameleon-tweaks): everyday system settings for openSUSE.

Your SSH servers in a list on the left, Konsole on the right, and saved passwords filled in for you,
in the spirit of the session list in MobaXterm on Windows.

- **Click a server to connect.** Each connection opens in its own tab, with real Konsole inside
  (KDE's Konsole component, the same one Dolphin and Kate use), so your Konsole profile, colors,
  copy and paste and scrollback all work as usual.
- **Saved passwords.** The first time, KDE's password window appears; tick **Remember password**
  and it's kept, encrypted, in KWallet. After that, clicking the server logs you in. This uses
  ksshaskpass, KDE's own ssh password helper, only for connections started in Chameleon Xterm.
- **Your servers in one place:** servers you add in the app, plus the hosts in `~/.ssh/config` and in
  Konsole's SSH Manager.
- **Right-click a server:** connect (also in a new tab), edit, **Forget Saved Password**, remove.
- If a server has no user name saved, the app asks for it once.
- When a connection closes, the tab offers to connect again.

Servers you add are stored in `~/.config/chameleon-xterm/servers.json` (names and addresses only,
never passwords). For servers you control, SSH keys are still better than passwords; KWallet can
remember a key's passphrase the same way.

## Install

With Chameleon Tweaks: open it and click Install next to Chameleon Xterm. Or:

```
sudo zypper install chameleon-xterm
```

(after adding the Chameleon Tweaks repository; see its README).

## Build from source

C++ with Qt 6 and KDE Frameworks 6 (KParts, KWallet), because Konsole's component can only be
embedded from C++.

```
sudo zypper install cmake gcc-c++ kf6-extra-cmake-modules kf6-kparts-devel kf6-kwallet-devel \
    kf6-kcoreaddons-devel qt6-widgets-devel
cmake -S . -B build -DBUILD_TESTING=ON && cmake --build build
build/bin/test-servers && build/bin/chameleon-xterm
```

Needs konsole-part and ksshaskpass6 at run time.

Not an official openSUSE or KDE product. MIT License.
