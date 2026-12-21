#include "ui_signal_id.hpp"

#include "portapack.hpp"
#include "file.hpp"
#include "file_path.hpp"
#include "rtc_time.hpp"
#include "string_format.hpp"
#include "ui_font_fixed_5x8.hpp"

#include <cstdio>

using namespace portapack;
using namespace ui;

namespace ui::external_app::signal_id {

static constexpr BandInfo kBands[NUM_BANDS] = {
    {13560000LL,   "13.5M NFC ", "NFC Cards / Hotel Door Pads",  "Full Whip", "RFID / NFC"},
    {121500000LL,  "121M  AIR ", "Airplanes / Airport ATC AM",   "Full Whip", "Voice Scan"},
    {144390000LL,  "144M  APRS", "Ham Radio & GPS Trackers",     "Full Whip", "Live GPS"},
    {156800000LL,  "156M  BOAT", "Coast Guard & Marine VHF",     "Full Whip", "Voice Scan"},
    {162475000LL,  "162M  NOAA", "24/7 Weather Alerts Broadcast","Full Whip", "Emergency"},
    {315000000LL,  "315M  CARS", "US Car Keyfobs & Tire TPMS",   "Half 6in",  "Auto Guard"},
    {433920000LL,  "433M  IOT ", "Smart Plugs, Fans & Gates",    "Half 6in",  "IoT / AirTag"},
    {462562500LL,  "462M  WALK", "Walkie-Talkies (FRS / GMRS)",  "Half 6in",  "Voice Scan"},
    {770000000LL,  "770M  P25 ", "Police / Fire / EMS Digital",  "Short 3in", "Recon"},
    {851000000LL,  "851M  PUB ", "Public Safety / Trunked",      "Short 3in", "Recon"},
    {915000000LL,  "915M  RFID", "Store UHF RFID / E-ZPass/Mesh","Short 3in", "RFID / NFC"},
    {1090000000LL, "1090M PLAN", "Commercial Aircraft ADS-B",    "Short 3in", "Air Radar"},
    {2437000000LL, "2.4G  WIFI", "Wi-Fi, Bluetooth, AirTag, Cam","Stub 1in",  "Wi-Fi / Cams"},
    {5800000000LL, "5.8G  FPV ", "5G Wi-Fi & FPV Drone Video",   "Stub 1in",  "Drone Watch"},
};

void SignalIdCanvas::update_state(const std::array<uint8_t, NUM_BANDS>* live,
                                  const std::array<uint8_t, NUM_BANDS>* peak,
                                  size_t selected, size_t scanning, bool held) {
    live_ = live;
    peak_ = peak;
    selected_ = selected;
    scanning_ = scanning;
    held_ = held;
    set_dirty();
}

void SignalIdCanvas::paint(Painter& painter) {
    const auto r = screen_rect();
    const Color bg{10, 10, 12};
    const Color gold{92, 212, 255};
    const Color amber{232, 128, 0};
    const Color bar_bg{24, 24, 30};

    painter.fill_rectangle(r, bg);
    painter.draw_rectangle(r, amber);

    if (!live_ || !peak_) return;

    for (size_t i = 0; i < NUM_BANDS; ++i) {
        const int16_t y = static_cast<int16_t>(r.top() + 3 + i * 15);
        const bool is_sel = (i == selected_);
        const bool is_scan = (i == scanning_);
        const uint8_t lv = (*live_)[i];
        const uint8_t pk = (*peak_)[i];

        Color rbg = is_sel ? Color{14, 38, 86} : bg;
        painter.fill_rectangle({r.left() + 1, y, r.width() - 2, 14}, rbg);

        Color lc = is_sel ? gold : (lv >= 55 ? Color{255, 96, 56} : Color::light_grey());
        if (is_scan && !held_) {
            painter.fill_rectangle({r.left() + 2, y + 3, 3, 8}, gold);
        }
        painter.draw_string({static_cast<Coord>(r.left() + 7), static_cast<Coord>(y + 3)},
                            ui::font::fixed_5x8, lc, rbg, kBands[i].short_name);

        // 3D Segmented LED VU Bar (22 crisp 5px segments with 1px dark groove + top sheen!)
        const int16_t bx = static_cast<int16_t>(r.left() + 68);
        constexpr int16_t bw = 132;
        constexpr int16_t segs = 22;
        const int16_t lit = static_cast<int16_t>((lv * segs + 50) / 100);
        for (int16_t s = 0; s < segs; ++s) {
            const int16_t sx = static_cast<int16_t>(bx + s * 6);
            if (s < lit) {
                Color sc = (s >= 16) ? Color{255, 64, 48} : ((s >= 10) ? amber : Color{0, 216, 132});
                Color hi = (s >= 16) ? Color{156, 228, 255} : ((s >= 10) ? Color{120, 224, 255} : Color{120, 255, 196});
                painter.fill_rectangle({sx, static_cast<Coord>(y + 3), 5, 8}, sc);
                painter.fill_rectangle({sx, static_cast<Coord>(y + 3), 5, 1}, hi);
            } else {
                painter.fill_rectangle({sx, static_cast<Coord>(y + 3), 5, 8}, bar_bg);
            }
        }
        // Glowing peak-hold marker
        const int16_t px = static_cast<int16_t>(bx + (pk * (bw - 2)) / 100);
        if (pk > 5) painter.fill_rectangle({px, static_cast<Coord>(y + 2), 2, 10}, gold);
        // Active sweep glow halo on currently sampled band
        if (is_scan && !held_) {
            painter.fill_rectangle({r.left() + 1, y, r.width() - 2, 1}, Color{36, 118, 224});
        }

        char pct[6];
        std::snprintf(pct, sizeof(pct), "%3u%%", static_cast<unsigned>(lv));
        painter.draw_string({static_cast<Coord>(r.left() + 205), static_cast<Coord>(y + 3)},
                            ui::font::fixed_5x8, lc, rbg, pct);
    }
}

SignalIdView::SignalIdView(NavigationView& nav) : nav_{nav} {
    add_children({&txt_hdr, &txt_what, &txt_tip, &canvas, &btn_hold, &btn_hot, &btn_save, &btn_clr});

    txt_hdr.set_style(Theme::getInstance()->fg_yellow);
    txt_what.set_style(Theme::getInstance()->fg_cyan);
    txt_tip.set_style(Theme::getInstance()->fg_green);

    btn_hold.on_select = [this](Button&) {
        held_ = !held_;
        btn_hold.set_text(held_ ? "SCAN" : "HOLD");
        if (held_) tune_band(selected_);
        update_card();
    };

    btn_hot.on_select = [this](Button&) {
        selected_ = hottest_;
        if (held_) tune_band(selected_);
        canvas.update_state(&live_, &peak_, selected_, cur_scan_, held_);
        update_card();
    };

    btn_save.on_select = [this](Button&) { save_report(); };

    btn_clr.on_select = [this](Button&) {
        live_.fill(0);
        peak_.fill(0);
        hottest_ = selected_;
        canvas.update_state(&live_, &peak_, selected_, cur_scan_, held_);
        update_card();
    };

    baseband::run_image(portapack::spi_flash::image_tag_capture);
    receiver_model.set_sampling_rate(3072000);
    receiver_model.set_baseband_bandwidth(2500000);
    receiver_model.set_lna(32);
    receiver_model.set_vga(24);
    receiver_model.set_rf_amp(false);
    receiver_model.enable();
    baseband::spectrum_streaming_start();

    tune_band(0);
    update_card();
}

SignalIdView::~SignalIdView() {
    baseband::spectrum_streaming_stop();
    receiver_model.disable();
    baseband::shutdown();
}

void SignalIdView::focus() { btn_hold.focus(); }

bool SignalIdView::on_encoder(const EncoderEvent delta) {
    if (delta > 0) selected_ = (selected_ + 1) % NUM_BANDS;
    else selected_ = (selected_ == 0) ? (NUM_BANDS - 1) : (selected_ - 1);
    if (held_) tune_band(selected_);
    canvas.update_state(&live_, &peak_, selected_, cur_scan_, held_);
    update_card();
    return true;
}

void SignalIdView::tune_band(size_t idx) {
    cur_scan_ = idx % NUM_BANDS;
    dwell_ = 0;
    receiver_model.set_target_frequency(kBands[cur_scan_].freq_hz);
}

void SignalIdView::on_channel_spectrum(const ChannelSpectrum* spectrum) {
    if (!spectrum) return;
    if (++dwell_ < 3) return;  // Wait 2 settle frames after retune

    // Measure peak RF power across valid inner spectrum bins (skip DC spike near bin 128)
    uint8_t mx = 0;
    for (size_t i = 16; i < 240; ++i) {
        if (i >= 124 && i <= 132) continue;
        if (spectrum->db[i] > mx) mx = spectrum->db[i];
    }
    int32_t pct = (static_cast<int32_t>(mx) - 45) * 100 / 135;
    if (pct < 2) pct = 2;
    if (pct > 99) pct = 99;
    const uint8_t p8 = static_cast<uint8_t>(pct);

    live_[cur_scan_] = p8;
    if (p8 > peak_[cur_scan_]) peak_[cur_scan_] = p8;

    uint8_t best_v = 0;
    for (size_t i = 0; i < NUM_BANDS; ++i) {
        if (peak_[i] > best_v) { best_v = peak_[i]; hottest_ = i; }
    }

    if (!held_) {
        tune_band((cur_scan_ + 1) % NUM_BANDS);
    } else {
        dwell_ = 2;
    }

    canvas.update_state(&live_, &peak_, selected_, cur_scan_, held_);
    update_card();
}

void SignalIdView::update_card() {
    const auto& b = kBands[selected_];
    const uint8_t lv = live_[selected_];
    const char* vtag = (lv >= 75) ? "HOT!" : ((lv >= 45) ? "ACTV" : "QUIET");
    char hbuf[38];
    std::snprintf(hbuf, sizeof(hbuf), "%s %u%%/PK%u%% %s",
                  b.short_name, static_cast<unsigned>(lv),
                  static_cast<unsigned>(peak_[selected_]), held_ ? "LOCK" : vtag);
    txt_hdr.set(hbuf);
    txt_what.set(b.what_it_is);

    char tbuf[34];
    std::snprintf(tbuf, sizeof(tbuf), "ANT:%s | %s", b.antenna_tip, b.best_app);
    txt_tip.set(tbuf);
}

void SignalIdView::save_report() {
    ensure_directory(logs_dir);
    File f;
    auto err = f.append(logs_dir / u"SIGNAL_ID.TXT");
    if (err.is_valid()) return;
    const auto dt = rtc_time::now();
    char hdr[48];
    std::snprintf(hdr, sizeof(hdr), "=== SIGNAL ID %02u:%02u:%02u ===",
                  static_cast<unsigned>(dt.hour()), static_cast<unsigned>(dt.minute()), static_cast<unsigned>(dt.second()));
    f.write_line(hdr);
    for (size_t i = 0; i < NUM_BANDS; ++i) {
        char ln[64];
        std::snprintf(ln, sizeof(ln), "%s live=%u%% peak=%u%% (%s)",
                      kBands[i].short_name, static_cast<unsigned>(live_[i]),
                      static_cast<unsigned>(peak_[i]), kBands[i].what_it_is);
        f.write_line(ln);
    }
    txt_tip.set("SAVED: /LOGS/SIGNAL_ID.TXT");
}

}  // namespace ui::external_app::signal_id
