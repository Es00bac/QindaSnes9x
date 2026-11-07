// SPDX-License-Identifier: GPL-3.0-or-later

#include "emu_settings.h"

#include "input_names.h"

#include <QDir>
#include <QFileInfo>

#include <variant>

namespace QindaSnes9x::Emu {

namespace {

using Member = std::variant<bool EmuConfig::*, int EmuConfig::*, double EmuConfig::*, std::string EmuConfig::*>;

struct Field
{
    const char *key;
    Member member;
};

// Every option the UI may edit. Keys are EmuConfig field names.
const Field kFields[] = {
    // General
    {"fullscreen_on_open", &EmuConfig::fullscreen_on_open},
    {"pause_emulation_when_unfocused", &EmuConfig::pause_emulation_when_unfocused},
    {"show_frame_rate", &EmuConfig::show_frame_rate},
    {"show_indicators", &EmuConfig::show_indicators},
    {"show_pressed_keys", &EmuConfig::show_pressed_keys},
    {"show_time", &EmuConfig::show_time},
    {"display_messages", &EmuConfig::display_messages},
    // Display
    {"bilinear_filter", &EmuConfig::bilinear_filter},
    {"maintain_aspect_ratio", &EmuConfig::maintain_aspect_ratio},
    {"use_integer_scaling", &EmuConfig::use_integer_scaling},
    {"aspect_ratio_numerator", &EmuConfig::aspect_ratio_numerator},
    {"aspect_ratio_denominator", &EmuConfig::aspect_ratio_denominator},
    {"show_overscan", &EmuConfig::show_overscan},
    {"high_resolution_effect", &EmuConfig::high_resolution_effect},
    // Sound
    {"playback_rate", &EmuConfig::playback_rate},
    {"audio_buffer_size_ms", &EmuConfig::audio_buffer_size_ms},
    {"input_rate", &EmuConfig::input_rate},
    {"dynamic_rate_control", &EmuConfig::dynamic_rate_control},
    {"dynamic_rate_limit", &EmuConfig::dynamic_rate_limit},
    {"mute_audio", &EmuConfig::mute_audio},
    {"mute_audio_during_alternate_speed", &EmuConfig::mute_audio_during_alternate_speed},
    {"sound_filter", &EmuConfig::sound_filter},
    // Emulation
    {"speed_sync_method", &EmuConfig::speed_sync_method},
    {"fast_forward_skip_frames", &EmuConfig::fast_forward_skip_frames},
    {"rewind_buffer_size", &EmuConfig::rewind_buffer_size},
    {"rewind_frame_interval", &EmuConfig::rewind_frame_interval},
    {"allow_invalid_vram_access", &EmuConfig::allow_invalid_vram_access},
    {"allow_opposing_dpad_directions", &EmuConfig::allow_opposing_dpad_directions},
    {"overclock", &EmuConfig::overclock},
    {"remove_sprite_limit", &EmuConfig::remove_sprite_limit},
    {"superfx_clock_multiplier", &EmuConfig::superfx_clock_multiplier},
    // Files
    {"sram_location", &EmuConfig::sram_location},
    {"state_location", &EmuConfig::state_location},
    {"cheat_location", &EmuConfig::cheat_location},
    {"patch_location", &EmuConfig::patch_location},
    {"export_location", &EmuConfig::export_location},
    {"sram_folder", &EmuConfig::sram_folder},
    {"state_folder", &EmuConfig::state_folder},
    {"cheat_folder", &EmuConfig::cheat_folder},
    {"patch_folder", &EmuConfig::patch_folder},
    {"export_folder", &EmuConfig::export_folder},
    {"sram_save_interval", &EmuConfig::sram_save_interval},
    // Controllers
    {"port_configuration", &EmuConfig::port_configuration},
    // Window
    {"main_window_width", &EmuConfig::main_window_width},
    {"main_window_height", &EmuConfig::main_window_height},
};

const Field *findField(const QString &key)
{
    const QByteArray utf8 = key.toUtf8();
    for (const Field &field : kFields) {
        if (utf8 == field.key) {
            return &field;
        }
    }
    return nullptr;
}

constexpr int kSlots = EmuConfig::allowed_bindings;
constexpr int kRecentLimit = 12;

QVariantList slotList(const EmuBinding *first)
{
    QVariantList slotEntries;
    for (int slot = 0; slot < kSlots; ++slot) {
        EmuBinding binding = first[slot];
        const bool set = binding.type != EmuBinding::None;
        slotEntries.append(QVariantMap {
            {QStringLiteral("config"), set ? QString::fromStdString(binding.to_config_string()) : QString()},
            {QStringLiteral("label"), set ? bindingLabel(binding) : QString()},
        });
    }
    return slotEntries;
}

EmuBinding parseBinding(const QString &configString)
{
    if (configString.trimmed().isEmpty()) {
        return EmuBinding {};
    }
    return EmuBinding::from_config_string(configString.toStdString());
}

} // namespace

EmuSettings::EmuSettings(QObject *parent)
    : QObject(parent)
    , configDir_(QString::fromStdString(EmuConfig::findConfigDir()))
{
    configFile_ = QDir(configDir_).filePath(QStringLiteral("qqsnes9x.conf"));
    saveTimer_.setSingleShot(true);
    saveTimer_.setInterval(400);
    connect(&saveTimer_, &QTimer::timeout, this, [this] { save(); });
}

void EmuSettings::load()
{
    config_.setDefaults();
    if (QFileInfo::exists(configFile_)) {
        config_.loadFile(configFile_.toStdString());
    } else {
        applyFirstRunDefaults();
        save();
    }
    ++revision_;
    emit changed();
    emit recentRomsChanged();
}

void EmuSettings::applyFirstRunDefaults()
{
    // Timer pacing runs at the SNES's own rate (Settings.FrameTime), so feed
    // the resampler the real APU rate and let dynamic rate control absorb
    // drift against the sound card clock. Upstream's 31979 Hz default
    // targets vsync to a 60 Hz display, which this frontend does not do.
    config_.input_rate = 32040;
    config_.dynamic_rate_control = true;
    config_.rewind_buffer_size = 32;
    // Three times the SNES picture plus the menu and status bands.
    config_.main_window_width = 816;
    config_.main_window_height = 744;
    const int rewindSlot = EmuConfig::eRewind * kSlots;
    if (config_.binding.shortcuts[rewindSlot].type == EmuBinding::None) {
        config_.binding.shortcuts[rewindSlot] = keyboardBinding(Qt::Key_Backspace);
    }
}

bool EmuSettings::save()
{
    saveTimer_.stop();
    if (!QDir().mkpath(configDir_)) {
        return false;
    }
    config_.saveFile(configFile_.toStdString());
    return true;
}

void EmuSettings::markChanged()
{
    ++revision_;
    emit changed();
    saveTimer_.start();
}

QVariant EmuSettings::value(const QString &key) const
{
    const Field *field = findField(key);
    if (field == nullptr) {
        qWarning("qqsnes9x: unknown setting %s", qPrintable(key));
        return {};
    }
    return std::visit([this](auto member) -> QVariant {
        const auto &stored = config_.*member;
        if constexpr (std::is_same_v<std::decay_t<decltype(stored)>, std::string>) {
            return QString::fromStdString(stored);
        } else {
            return QVariant::fromValue(stored);
        }
    }, field->member);
}

void EmuSettings::setValue(const QString &key, const QVariant &value)
{
    const Field *field = findField(key);
    if (field == nullptr) {
        qWarning("qqsnes9x: unknown setting %s", qPrintable(key));
        return;
    }
    const bool differs = std::visit([this, &value](auto member) -> bool {
        auto &stored = config_.*member;
        using T = std::decay_t<decltype(stored)>;
        T next {};
        if constexpr (std::is_same_v<T, std::string>) {
            next = value.toString().toStdString();
        } else if constexpr (std::is_same_v<T, bool>) {
            next = value.toBool();
        } else if constexpr (std::is_same_v<T, int>) {
            next = value.toInt();
        } else {
            next = value.toDouble();
        }
        if (stored == next) {
            return false;
        }
        stored = next;
        return true;
    }, field->member);
    if (differs) {
        markChanged();
    }
}

void EmuSettings::restoreDefaults()
{
    const auto recent = config_.recently_used;
    const auto lastFolder = config_.last_rom_folder;
    config_.setDefaults();
    applyFirstRunDefaults();
    config_.recently_used = recent;
    config_.last_rom_folder = lastFolder;
    markChanged();
}

// ---- Bindings ------------------------------------------------------------------

QStringList EmuSettings::buttonNames() const
{
    return snesButtonNames();
}

QVariantList EmuSettings::padBindings(int port) const
{
    QVariantList rows;
    if (port < 0 || port >= 5) {
        return rows;
    }
    const QStringList names = snesButtonNames();
    for (int button = 0; button < EmuConfig::num_controller_bindings; ++button) {
        rows.append(QVariantMap {
            {QStringLiteral("button"), button},
            {QStringLiteral("name"), names.value(button)},
            {QStringLiteral("slots"), slotList(&config_.binding.controller[port].buttons[button * kSlots])},
        });
    }
    return rows;
}

QVariantList EmuSettings::hotkeyBindings() const
{
    QVariantList rows;
    for (const HotkeySpec &hotkey : supportedHotkeys()) {
        rows.append(QVariantMap {
            {QStringLiteral("shortcut"), hotkey.shortcut},
            {QStringLiteral("name"), QString::fromUtf8(hotkey.label)},
            {QStringLiteral("hold"), hotkey.hold},
            {QStringLiteral("slots"), slotList(&config_.binding.shortcuts[hotkey.shortcut * kSlots])},
        });
    }
    return rows;
}

void EmuSettings::setPadBinding(int port, int button, int slot, const QString &configString)
{
    if (port < 0 || port >= 5 || button < 0 || button >= EmuConfig::num_controller_bindings
        || slot < 0 || slot >= kSlots) {
        return;
    }
    config_.binding.controller[port].buttons[button * kSlots + slot] = parseBinding(configString);
    markChanged();
}

void EmuSettings::setHotkeyBinding(int shortcut, int slot, const QString &configString)
{
    if (shortcut < 0 || shortcut >= EmuConfig::num_shortcuts || slot < 0 || slot >= kSlots) {
        return;
    }
    config_.binding.shortcuts[shortcut * kSlots + slot] = parseBinding(configString);
    markChanged();
}

void EmuSettings::resetPadBindings(int port)
{
    if (port < 0 || port >= 5) {
        return;
    }
    if (port == 0) {
        // Upstream's controller section (4) restores the keyboard pad for
        // port 1 and clears the rest; keep the other ports as they were.
        // AGENT-GUARD: binding.controller is a C array; `auto copy = array`
        // would copy a pointer to the storage setDefaults() clears.
        using Pad = std::remove_reference_t<decltype(config_.binding.controller[0])>;
        Pad others[5];
        for (int other = 1; other < 5; ++other) {
            others[other] = config_.binding.controller[other];
        }
        const int portConfiguration = config_.port_configuration;
        config_.setDefaults(4);
        config_.port_configuration = portConfiguration;
        for (int other = 1; other < 5; ++other) {
            config_.binding.controller[other] = others[other];
        }
    } else {
        for (EmuBinding &binding : config_.binding.controller[port].buttons) {
            binding = EmuBinding {};
        }
    }
    markChanged();
}

QString EmuSettings::keyBindingConfig(int qtKey) const
{
    EmuBinding binding = keyboardBinding(qtKey);
    return QString::fromStdString(binding.to_config_string());
}

QString EmuSettings::bindingLabel(const QString &configString) const
{
    return Emu::bindingLabel(configString.toStdString());
}

int EmuSettings::addStandardPadBindings(const std::vector<std::tuple<int, int, int, EmuBinding>> &bindings)
{
    int added = 0;
    for (const auto &[port, button, slot, binding] : bindings) {
        EmuBinding &target = config_.binding.controller[port].buttons[button * kSlots + slot];
        if (target.type == EmuBinding::None) {
            target = binding;
            ++added;
        }
    }
    if (added > 0) {
        markChanged();
    }
    return added;
}

bool EmuSettings::hasPadBindings(int port) const
{
    for (const EmuBinding &binding : config_.binding.controller[port].buttons) {
        if (binding.type == EmuBinding::Joystick) {
            return true;
        }
    }
    return false;
}

int EmuSettings::keyboardHotkey(int qtKey) const
{
    const EmuBinding live = keyboardBinding(qtKey);
    for (const HotkeySpec &hotkey : supportedHotkeys()) {
        for (int slot = 0; slot < kSlots; ++slot) {
            if (sameInput(config_.binding.shortcuts[hotkey.shortcut * kSlots + slot], live)) {
                return hotkey.shortcut;
            }
        }
    }
    return -1;
}

// ---- Session bookkeeping ---------------------------------------------------------

QStringList EmuSettings::recentRoms() const
{
    QStringList roms;
    for (const std::string &path : config_.recently_used) {
        if (!path.empty()) {
            roms.append(QString::fromStdString(path));
        }
    }
    return roms;
}

QString EmuSettings::lastRomFolder() const
{
    return QString::fromStdString(config_.last_rom_folder);
}

void EmuSettings::addRecentRom(const QString &path)
{
    const std::string entry = path.toStdString();
    auto &recent = config_.recently_used;
    std::erase(recent, entry);
    recent.insert(recent.begin(), entry);
    if (recent.size() > std::size_t(kRecentLimit)) {
        recent.resize(kRecentLimit);
    }
    config_.last_rom_folder = QFileInfo(path).absolutePath().toStdString();
    emit recentRomsChanged();
    markChanged();
}

void EmuSettings::clearRecentRoms()
{
    config_.recently_used.clear();
    emit recentRomsChanged();
    markChanged();
}

void EmuSettings::setLastRomFolder(const QString &folder)
{
    config_.last_rom_folder = folder.toStdString();
    saveTimer_.start();
}

void EmuSettings::setWindowSize(int width, int height)
{
    if (config_.main_window_width == width && config_.main_window_height == height) {
        return;
    }
    config_.main_window_width = width;
    config_.main_window_height = height;
    saveTimer_.start(); // window geometry is not an emulator setting: no changed()
}

} // namespace QindaSnes9x::Emu
