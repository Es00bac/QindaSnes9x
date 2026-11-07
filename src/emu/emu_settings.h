// SPDX-License-Identifier: GPL-3.0-or-later
//
// QML face of upstream's EmuConfig: every option the UI edits is addressed by
// its EmuConfig field name ("bilinear_filter", "speed_sync_method", ...)
// through value()/setValue(), so the QML pages, the stored INI keys and the
// upstream struct share one vocabulary. Bindings use upstream's config-string
// format and are edited per port/button/slot.
//
// The file lives beside upstream snes9x-qt's in the Snes9x config folder
// (~/.config/snes9x/qqsnes9x.conf). Save files use upstream's naming and
// folder rules, so both frontends find each other's SRAM, states and cheats
// when their folder choices match; window, display and bindings stay apart.
//
// AGENT-CONTRACT: changed() fires after every edit; EmuSession forwards the
// new config to the emulation thread and schedules a save. QML bindings that
// read value() must also depend on `revision` to re-evaluate.

#pragma once

#include "EmuConfig.hpp"

#include <QObject>
#include <QString>
#include <QStringList>
#include <QTimer>
#include <QVariant>
#include <QVariantList>

#include <tuple>
#include <vector>

namespace QindaSnes9x::Emu {

class EmuSettings final : public QObject
{
    Q_OBJECT
    Q_PROPERTY(int revision READ revision NOTIFY changed FINAL)
    Q_PROPERTY(QStringList recentRoms READ recentRoms NOTIFY recentRomsChanged FINAL)
    Q_PROPERTY(QString lastRomFolder READ lastRomFolder NOTIFY changed FINAL)
    Q_PROPERTY(QString configFile READ configFile CONSTANT FINAL)
    Q_PROPERTY(QString configDir READ configDir CONSTANT FINAL)

public:
    explicit EmuSettings(QObject *parent = nullptr);

    // Reads the stored file, or applies first-run defaults and writes it.
    void load();
    [[nodiscard]] const EmuConfig &config() const { return config_; }

    [[nodiscard]] int revision() const { return revision_; }
    [[nodiscard]] QStringList recentRoms() const;
    [[nodiscard]] QString lastRomFolder() const;
    [[nodiscard]] QString configFile() const { return configFile_; }
    [[nodiscard]] QString configDir() const { return configDir_; }

    Q_INVOKABLE QVariant value(const QString &key) const;
    Q_INVOKABLE void setValue(const QString &key, const QVariant &value);
    Q_INVOKABLE void restoreDefaults();
    Q_INVOKABLE bool save();

    // ---- Bindings ---------------------------------------------------------
    Q_INVOKABLE QStringList buttonNames() const;
    // [{button, name, slots: [{config, label}, ×4]}]
    Q_INVOKABLE QVariantList padBindings(int port) const;
    // [{shortcut, name, hold, slots: [{config, label}, ×4]}]
    Q_INVOKABLE QVariantList hotkeyBindings() const;
    Q_INVOKABLE void setPadBinding(int port, int button, int slot, const QString &configString);
    Q_INVOKABLE void setHotkeyBinding(int shortcut, int slot, const QString &configString);
    Q_INVOKABLE void resetPadBindings(int port);
    Q_INVOKABLE QString keyBindingConfig(int qtKey) const;
    Q_INVOKABLE QString bindingLabel(const QString &configString) const;
    // Fill empty slots with standard-layout pad bindings; returns how many.
    int addStandardPadBindings(const std::vector<std::tuple<int, int, int, EmuBinding>> &bindings);
    [[nodiscard]] bool hasPadBindings(int port) const;
    // Hotkey (EmuConfig::Shortcut) bound to this key, or -1.
    [[nodiscard]] int keyboardHotkey(int qtKey) const;

    // ---- Session bookkeeping ----------------------------------------------
    void addRecentRom(const QString &path);
    Q_INVOKABLE void clearRecentRoms();
    void setLastRomFolder(const QString &folder);
    void setWindowSize(int width, int height);

signals:
    void changed();
    void recentRomsChanged();

private:
    void markChanged();
    void applyFirstRunDefaults();

    EmuConfig config_;
    QString configDir_;
    QString configFile_;
    QTimer saveTimer_;
    int revision_ = 0;
};

} // namespace QindaSnes9x::Emu
