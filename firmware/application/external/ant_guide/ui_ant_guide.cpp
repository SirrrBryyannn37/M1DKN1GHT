#include "ui_ant_guide.hpp"
#include "app_settings.hpp"
#include "portapack.hpp"
#include "portapack_persistent_memory.hpp"

using namespace portapack;

namespace ui::external_app::ant_guide {

static std::string u64s(uint64_t v) {
    if (v == 0) return "0";
    char b[24]; size_t n = 0;
    while (v > 0 && n < sizeof(b)) { b[n++] = static_cast<char>('0' + (v % 10ULL)); v /= 10ULL; }
    std::string s;
    while (n > 0) s.push_back(b[--n]);
    return s;
}

static std::string mm_to_cm_in(uint64_t mm) {
    // cm = mm/10.x, inches = mm*100/2540 -> tenths of inch
    uint64_t cm_w = mm / 10ULL;
    uint64_t cm_d = mm % 10ULL;
    uint64_t in10 = (mm * 100ULL + 127ULL) / 254ULL;  // tenths of an inch (1 in = 25.4 mm)
    uint64_t in_w = in10 / 10ULL;
    uint64_t in_d = in10 % 10ULL;
    return u64s(in_w) + "." + u64s(in_d) + " in (" + u64s(cm_w) + "." + u64s(cm_d) + " cm)";
}

static constexpr int64_t BAND_FREQS[10] = {
    121500000LL, 162550000LL, 315000000LL, 433920000LL, 462675000LL,
    770000000LL, 915000000LL, 1090000000LL, 2437000000LL, 5800000000LL
};

AntGuideView::AntGuideView(ui::NavigationView& nav) : nav_{nav} {
    add_children({&lbl_band, &opt_band, &lbl_freq, &fld_freq,
                  &txt_div1, &txt_ant1, &txt_ant2, &txt_len1, &txt_len2,
                  &txt_div2, &txt_gain, &txt_note, &btn_apply, &txt_ok, &btn_done});

    txt_div1.set_style(ui::Theme::getInstance()->fg_yellow);
    txt_div2.set_style(ui::Theme::getInstance()->fg_yellow);
    txt_ant1.set_style(ui::Theme::getInstance()->fg_cyan);
    txt_ant2.set_style(ui::Theme::getInstance()->fg_green);
    txt_gain.set_style(ui::Theme::getInstance()->fg_cyan);
    txt_ok.set_style(ui::Theme::getInstance()->fg_green);

    opt_band.on_change = [this](size_t idx, ui::OptionsField::value_t) {
        if (idx < 10) {
            freq_hz_ = BAND_FREQS[idx];
            fld_freq.set_value(freq_hz_);
            update_advice();
        }
    };
    fld_freq.on_change = [this](rf::Frequency f) {
        freq_hz_ = f;
        update_advice();
    };
    fld_freq.on_edit = [this]() {
        auto v = nav_.push<ui::FrequencyKeypadView>(freq_hz_);
        v->on_changed = [this](rf::Frequency f) {
            freq_hz_ = f;
            fld_freq.set_value(f);
            update_advice();
        };
    };
    btn_apply.on_select = [this](ui::Button&) {
        receiver_model.set_target_frequency(freq_hz_);
        receiver_model.set_lna(rec_lna_);
        receiver_model.set_vga(rec_vga_);
        receiver_model.set_rf_amp(rec_amp_);
        persistent_memory::set_target_frequency(freq_hz_);

        SettingBindings bindings;
        uint8_t lna = rec_lna_;
        uint8_t vga = rec_vga_;
        uint8_t amp = rec_amp_ ? 1 : 0;
        uint32_t rx_freq = static_cast<uint32_t>(freq_hz_);
        if (freq_hz_ <= 4294967295LL) {
            bindings.emplace_back("rx_frequency"sv, &rx_freq);
        }
        bindings.emplace_back("lna"sv, &lna);
        bindings.emplace_back("vga"sv, &vga);
        bindings.emplace_back("rx_amp"sv, &amp);
        bool saved = save_settings("rx_ghost_spec"sv, bindings);
        txt_ok.set(saved ? "APPLIED + SAVED (SPEC INI)" : "APPLIED TO SESSION (NO SD)");
    };
    btn_done.on_select = [this](ui::Button&) { nav_.pop(); };

    opt_band.set_selected_index(3, false);
    fld_freq.set_value(freq_hz_);
    update_advice();
}

void AntGuideView::focus() { opt_band.focus(); }

void AntGuideView::update_advice() {
    uint64_t f_mhz = static_cast<uint64_t>(freq_hz_ > 1000000LL ? freq_hz_ : 1000000LL) / 1000000ULL;
    if (f_mhz == 0) f_mhz = 1;
    // Quarter-wave in mm: (300000 / f_mhz) / 4 * 0.95 velocity factor = 71250 / f_mhz
    uint64_t qw_mm = 71250ULL / f_mhz;
    uint64_t hw_mm = 142500ULL / f_mhz;

    txt_len1.set("1/4 Whip: " + mm_to_cm_in(qw_mm));
    txt_len2.set("1/2 Dip : " + mm_to_cm_in(hw_mm));

    if (f_mhz < 200) {
        txt_ant1.set("Omni: Long Telescopic Whip");
        txt_ant2.set("DF  : VHF Dip/Loop/LPDA");
        rec_amp_ = false; rec_lna_ = 24; rec_vga_ = 24;
        txt_note.set("Keep AMP OFF near FM towers");
    } else if (f_mhz < 600) {
        txt_ant1.set("Omni: ANT500/UHF Whip");
        txt_ant2.set("DF  : 433M Yagi or LPDA");
        rec_amp_ = false; rec_lna_ = 32; rec_vga_ = 24;
        txt_note.set("Great for 315/433/GMRS");
    } else if (f_mhz < 1020) {
        txt_ant1.set("Omni: 800/915M Stubby");
        txt_ant2.set("DF  : 915M Yagi or LPDA");
        rec_amp_ = false; rec_lna_ = 32; rec_vga_ = 24;
        txt_note.set("Ideal for Cell/LoRa/RFID");
    } else if (f_mhz < 1500) {
        txt_ant1.set("Omni: 1090M ADS-B Whip");
        txt_ant2.set("DF  : 1GHz+ LPDA / Patch");
        rec_amp_ = true; rec_lna_ = 40; rec_vga_ = 32;
        txt_note.set("AMP ON helps weak ADS-B");
    } else if (f_mhz < 3500) {
        txt_ant1.set("Omni: 2.4G WiFi/BLE Duck");
        txt_ant2.set("DF  : 2.4G Patch/LPDA/Yagi");
        rec_amp_ = false; rec_lna_ = 24; rec_vga_ = 24;
        txt_note.set("Point patch for DF Radar");
    } else {
        txt_ant1.set("Omni: 5.8G Pagoda/CP");
        txt_ant2.set("DF  : 5.8G Patch/Helical");
        rec_amp_ = true; rec_lna_ = 32; rec_vga_ = 28;
        txt_note.set("High-gain patch for FPV/Cam");
    }
    txt_gain.set(std::string("AMP:") + (rec_amp_ ? "ON " : "OFF") +
                 " LNA:" + u64s(rec_lna_) + " VGA:" + u64s(rec_vga_));
}

}  // namespace ui::external_app::ant_guide
