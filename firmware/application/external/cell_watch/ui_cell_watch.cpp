/*
 * M1DKN1GHT Stingray & GPS Defense v1.8 - Real 2MHz FFT Narrowband 2G/IMSI & GNSS Spoof Monitor
 */
#include "ui_cell_watch.hpp"

#include "baseband_api.hpp"
#include "portapack.hpp"
#include "ui_font_fixed_5x8.hpp"

#include <cstdio>
#include <cstdlib>
#include <cstring>

using namespace portapack;

namespace ui::external_app::cell_watch {

static constexpr CellBand kBands[NUM_CH] = {
    {739000000LL,  "739 LTE ", "AT&T/TMo 4G B12", false, false},
    {751000000LL,  "751 VZW ", "Verizon 4G B13 ", false, false},
    {880000000LL,  "880 2G! ", "2G Stingray Bnd", false, true},
    {1960000000LL, "1.9 PCS ", "PCS 2G/4G/5G B2", false, true},
    {2135000000LL, "2.1 AWS ", "AWS 4G/5G B4/66", false, false},
    {2595000000LL, "2.6 5G  ", "Mid-Band 5G B41", false, false},
    {1575420000LL, "GPS  L1 ", "GPS (Low=Safe!)", true,  false},
    {1602000000LL, "GLONASS ", "SatNav (Hi=Jam)", true,  false},
};

static int pct_to_dbm(uint8_t pct) {
    return -106 + (static_cast<int>(pct) * 76) / 100;
}

static void fmt_deg(float v, char* out, size_t n, int dec) {
    float s = (dec == 5) ? 100000.0f : 1000.0f;
    int32_t sc = static_cast<int32_t>(v * s + (v >= 0.0f ? 0.5f : -0.5f));
    const char* sgn = (sc < 0) ? "-" : "";
    uint32_t u = (sc < 0) ? static_cast<uint32_t>(-sc) : static_cast<uint32_t>(sc);
    if (dec == 5) {
        std::snprintf(out, n, "%s%lu.%05lu", sgn,
                      static_cast<unsigned long>(u / 100000u),
                      static_cast<unsigned long>(u % 100000u));
    } else {
        std::snprintf(out, n, "%s%lu.%03lu", sgn,
                      static_cast<unsigned long>(u / 1000u),
                      static_cast<unsigned long>(u % 1000u));
    }
}

void CellWatchCanvas::paint(ui::Painter& painter) {
    const auto r = screen_rect();
    const ui::Color bg{6, 9, 16};
    const ui::Color cobalt{28, 136, 255};
    const ui::Color ice{92, 212, 255};
    const ui::Color navy{10, 24, 54};
    const ui::Color border{24, 62, 136};
    const ui::Color green{0, 232, 136};
    const ui::Color red{255, 52, 64};
    const ui::Color bright{236, 244, 255};
    const ui::Color dim{112, 148, 204};
    const ui::Font& f5 = ui::font::fixed_5x8;

    const bool any_high = (cell_risk_ >= 55 || gnss_risk_ >= 45);
    const ui::Color frame = any_high ? red : cobalt;
    const ui::Color hbg = any_high ? ui::Color(92, 14, 18) : navy;

    painter.fill_rectangle(r, bg);
    painter.draw_rectangle({r.left() + 2, r.top() + 2, r.width() - 4, r.height() - 4}, frame);
    painter.fill_rectangle({r.left() + 3, r.top() + 3, r.width() - 6, 17}, hbg);
    painter.draw_string({r.left() + 7, r.top() + 7}, f5, any_high ? red : ice, hbg,
                        any_high ? "!! STINGRAY / GPS SPOOF ALERT !!"
                                 : (learning_ ? "LEARNING HOME TOWER BASELINE..."
                                              : "STINGRAY + GPS SPOOF DEFENSE"));

    // Dual Plain-English Risk Cards (y=22..54)
    const ui::Rect ccard{r.left() + 6, r.top() + 22, 111, 32};
    const ui::Rect gcard{r.left() + 123, r.top() + 22, 111, 32};
    const ui::Color cc = (cell_risk_ >= 55) ? red : ((cell_risk_ >= 28) ? ice : green);
    const ui::Color gc = (gnss_risk_ >= 45) ? red : ((gnss_risk_ >= 25) ? ice : green);

    painter.fill_rectangle(ccard, ui::Color(10, 16, 30));
    painter.draw_rectangle(ccard, cc);
    painter.draw_string({ccard.left() + 5, ccard.top() + 3}, f5, dim, ui::Color(10, 16, 30), "STINGRAY / 2G:");
    char cb[24];
    std::snprintf(cb, sizeof(cb), "%2u%% %s", static_cast<unsigned>(cell_risk_),
                  (cell_risk_ >= 55) ? "SUSPECT!" : ((cell_risk_ >= 28) ? "WATCH" : "SAFE/OK"));
    painter.draw_string({ccard.left() + 5, ccard.top() + 16}, f5, cc, ui::Color(10, 16, 30), cb);

    painter.fill_rectangle(gcard, ui::Color(10, 16, 30));
    painter.draw_rectangle(gcard, gc);
    painter.draw_string({gcard.left() + 5, gcard.top() + 3}, f5, dim, ui::Color(10, 16, 30), "GPS JAM/SPOOF:");
    char gb[24];
    std::snprintf(gb, sizeof(gb), "%2u%% %s", static_cast<unsigned>(gnss_risk_),
                  (gnss_risk_ >= 45) ? "SPOOF!!" : ((gnss_risk_ >= 25) ? "NOISY" : "CLEAN"));
    painter.draw_string({gcard.left() + 5, gcard.top() + 16}, f5, gc, ui::Color(10, 16, 30), gb);

    // Column Header (y=57..65)
    painter.draw_string({r.left() + 8, r.top() + 57}, f5, dim, bg,
                        "BAND     LIVE POWER (G=BASE)  dBm/ST");

    // 8-Band Live Spectrum Power Bars (y=67..187, 15px pitch)
    for (size_t i = 0; i < NUM_CH; ++i) {
        const ui::Coord y = static_cast<ui::Coord>(r.top() + 67 + i * 15);
        const bool sel = (i == sel_idx_);
        const bool cur = (i == scan_idx_);
        const uint8_t lv = live_ ? (*live_)[i] : 0;
        const uint8_t bv = base_ ? (*base_)[i] : 0;
        const uint8_t pk = peak_ ? (*peak_)[i] : 0;
        const bool nb = nb_flag_ ? (*nb_flag_)[i] : false;
        const bool hot = kBands[i].is_gnss
                             ? (lv >= 44)
                             : (nb || (!learning_ && lv > static_cast<uint16_t>(bv) + 18) || lv >= 82);

        const ui::Color rbg = sel ? ui::Color(14, 34, 74) : bg;
        painter.fill_rectangle({r.left() + 4, y, r.width() - 8, 14}, rbg);
        if (cur) painter.fill_rectangle({r.left() + 4, y + 1, 2, 12}, ice);

        painter.draw_string({r.left() + 8, y + 3}, f5,
                            hot ? red : (kBands[i].is_gnss ? ice : bright), rbg, kBands[i].tag);

        const ui::Coord bx = static_cast<ui::Coord>(r.left() + 54);
        const ui::Dim bw = 102;
        painter.fill_rectangle({bx, y + 2, bw, 10}, ui::Color(10, 16, 30));
        painter.draw_rectangle({bx, y + 2, bw, 10}, border);

        const ui::Dim lpix = static_cast<ui::Dim>((static_cast<uint32_t>(lv) * (bw - 2)) / 100u);
        const ui::Dim bpix = static_cast<ui::Dim>((static_cast<uint32_t>(bv) * (bw - 2)) / 100u);
        const ui::Dim ppix = static_cast<ui::Dim>((static_cast<uint32_t>(pk) * (bw - 2)) / 100u);
        if (lpix > 0) {
            painter.fill_rectangle({bx + 1, y + 3, lpix, 8},
                                   hot ? red : (kBands[i].is_gnss ? ice : cobalt));
        }
        if (bpix > 1 && bpix < bw - 2) {
            painter.fill_rectangle({static_cast<ui::Coord>(bx + 1 + bpix), y + 1, 2, 12}, green);
        }
        if (ppix > 1 && ppix < bw - 2) {
            painter.fill_rectangle({static_cast<ui::Coord>(bx + 1 + ppix), y + 2, 1, 10}, bright);
        }

        const char* st = nb ? "2G!" : (hot ? "HI!" : "OK ");
        char val[20];
        std::snprintf(val, sizeof(val), "%4ddB %s", pct_to_dbm(lv), st);
        painter.draw_string({r.left() + 160, y + 3}, f5, hot ? red : (lv > 35 ? ice : dim), rbg, val);
    }

    // Selected Band Explanation + Actionable Countermeasure Card (y=190..251)
    const ui::Rect dbox{r.left() + 6, r.top() + 190, r.width() - 12, 60};
    painter.fill_rectangle(dbox, navy);
    painter.draw_rectangle(dbox, any_high ? red : border);

    const size_t si = sel_idx_ % NUM_CH;
    const auto& sb = kBands[si];
    const uint8_t sp = par_ ? (*par_)[si] : 0;
    char ln1[44];
    std::snprintf(ln1, sizeof(ln1), "%.7s %s (SPIKE:%udB)", sb.tag, sb.desc, static_cast<unsigned>(sp));
    painter.draw_string({dbox.left() + 5, dbox.top() + 4}, f5, ice, navy, ln1);

    const char* act = nullptr;
    ui::Color act_col = bright;
    if (cell_risk_ >= 55) {
        act = "ACT: TURN OFF 2G/AIRPLANE | [HUNT]!";
        act_col = red;
    } else if (gnss_risk_ >= 45) {
        act = "ACT: GPS SPOOF/JAM! TAP [HUNT]!";
        act_col = red;
    } else if (sb.is_gnss) {
        act = "SPACE GPS IS FAINT: HIGH BAR=SPOOF";
    } else if (sb.watch_2g) {
        act = "SHARP 2G SPIKE(>9dB)=STINGRAY FLAG";
    } else {
        act = "WHEEL=BAND | [BASE]=SAVE | [HUNT]";
    }
    painter.draw_string({dbox.left() + 5, dbox.top() + 18}, f5, act_col, navy, act);

    char ln3[44];
    if (has_gps_) {
        char la[12]{}, lo[12]{};
        fmt_deg(lat_, la, sizeof(la), 3);
        fmt_deg(lon_, lo, sizeof(lo), 3);
        std::snprintf(ln3, sizeof(ln3), "%s:%s,%s %s",
                      live_gps_ ? "GPS" : "HOM", la, lo,
                      saved_base_ ? "[HOME SAVED]" : "[LIVE BASE]");
    } else {
        std::snprintf(ln3, sizeof(ln3), "BASE:%s | TAP [HUNT] TO LOCATE",
                      saved_base_ ? "HOME SAVED" : "LIVE LEARN");
    }
    painter.draw_string({dbox.left() + 5, dbox.top() + 32}, f5, has_gps_ ? green : dim, navy, ln3);

    char ln4[44];
    std::snprintf(ln4, sizeof(ln4), "%.36s", status_);
    painter.draw_string({dbox.left() + 5, dbox.top() + 46}, f5, any_high ? red : ice, navy, ln4);
}

CellWatchView::CellWatchView(ui::NavigationView& nav) : nav_{nav} {
    add_children({&canvas, &btn_hold, &btn_gnss, &btn_base, &btn_hunt, &btn_log});

    btn_hold.on_select = [this](ui::Button&) {
        held_ = !held_;
        btn_hold.set_text(held_ ? "SCAN" : "HOLD");
        if (held_) tune_ch(sel_idx_);
        status_str_ = held_ ? "LOCKED ON BAND (TAP SCAN)" : "SCANNING ALL 8 CELL+GPS BANDS";
        refresh();
    };
    btn_gnss.on_select = [this](ui::Button&) {
        sel_idx_ = 6;
        held_ = true;
        btn_hold.set_text("SCAN");
        tune_ch(6);
        status_str_ = "LOCKED 1575.42MHz GPS L1 WATCH";
        refresh();
    };
    btn_base.on_select = [this](ui::Button&) {
        learning_ = true;
        learn_sec_ = 6;
        base_.fill(0);
        peak_.fill(0);
        nb_flag_.fill(false);
        auto_logged_alert_ = false;
        status_str_ = "LEARNING & SAVING HOME BASELINE...";
        refresh();
    };
    btn_hunt.on_select = [this](ui::Button&) { handoff_geiger(); };
    btn_log.on_select = [this](ui::Button&) { save_csv("MANUAL"); };

    load_home_gps();
    if (load_saved_baseline()) {
        learning_ = false;
        learn_sec_ = 0;
        saved_base_ = true;
        status_str_ = "HOME BASE LOADED | WATCHING 8 BANDS";
    }
    sig_tick_ = rtc_time::signal_tick_second += [this]() { on_tick_second(); };

    baseband::run_image(portapack::spi_flash::image_tag_capture);
    receiver_model.set_modulation(ReceiverModel::Mode::Capture);
    receiver_model.set_sampling_rate(8000000);
    receiver_model.set_baseband_bandwidth(2500000);
    receiver_model.set_lna(24);
    receiver_model.set_vga(20);
    receiver_model.set_rf_amp(false);
    baseband::set_sample_rate(2000000, OversampleRate::x4);
    receiver_model.enable();
    baseband::spectrum_streaming_start();

    tune_ch(0);
    refresh();
}

CellWatchView::~CellWatchView() {
    rtc_time::signal_tick_second -= sig_tick_;
    baseband::spectrum_streaming_stop();
    receiver_model.disable();
    baseband::shutdown();
}

void CellWatchView::focus() { btn_hold.focus(); }

bool CellWatchView::on_encoder(const ui::EncoderEvent delta) {
    if (delta > 0) sel_idx_ = (sel_idx_ + 1) % NUM_CH;
    else sel_idx_ = (sel_idx_ == 0) ? (NUM_CH - 1) : (sel_idx_ - 1);
    if (held_) tune_ch(sel_idx_);
    refresh();
    return true;
}

void CellWatchView::load_home_gps() {
    File f{};
    if (!f.open(u"GPS/HOME.TXT").is_valid()) {
        char buf[64]{};
        auto res = f.read(buf, sizeof(buf) - 1);
        if (res.is_ok() && res.value() > 3) {
            buf[res.value()] = '\0';
            char* comma = nullptr;
            for (size_t i = 0; buf[i]; ++i) {
                if (buf[i] == ',') { comma = &buf[i]; break; }
            }
            if (comma) {
                *comma = '\0';
                float la = std::strtof(buf, nullptr);
                float lo = std::strtof(comma + 1, nullptr);
                if (la != 0.0f || lo != 0.0f) {
                    my_lat_ = la; my_lon_ = lo; has_home_gps_ = true;
                }
            }
        }
    }
}

bool CellWatchView::load_saved_baseline() {
    File f{};
    if (f.open(u"SETTINGS/CELL_BASE.TXT").is_valid()) return false;
    char buf[96]{};
    auto res = f.read(buf, sizeof(buf) - 1);
    if (!res.is_ok() || res.value() < 8) return false;
    buf[res.value()] = '\0';
    const char* p = buf;
    for (size_t i = 0; i < NUM_CH; ++i) {
        while (*p == ' ' || *p == ',') ++p;
        if (*p < '0' || *p > '9') return false;
        unsigned long v = std::strtoul(p, const_cast<char**>(&p), 10);
        base_[i] = static_cast<uint8_t>(v > 99 ? 99 : v);
    }
    return true;
}

void CellWatchView::save_baseline() {
    ensure_directory(u"SETTINGS");
    File f{};
    if (!f.create(u"SETTINGS/CELL_BASE.TXT").is_valid()) {
        char buf[64];
        std::snprintf(buf, sizeof(buf), "%u,%u,%u,%u,%u,%u,%u,%u\r\n",
                      base_[0], base_[1], base_[2], base_[3],
                      base_[4], base_[5], base_[6], base_[7]);
        f.write(buf, std::strlen(buf));
        saved_base_ = true;
    }
}

void CellWatchView::tune_ch(size_t idx) {
    scan_idx_ = idx % NUM_CH;
    dwell_ = 0;
    receiver_model.set_target_frequency(kBands[scan_idx_].freq_hz);
}

void CellWatchView::recompute_risks() {
    if (learning_) {
        cell_risk_ = 0;
        gnss_risk_ = 0;
        return;
    }
    uint32_t cr = 0;
    for (size_t i = 0; i < 6; ++i) {
        int32_t delta = static_cast<int32_t>(live_[i]) - static_cast<int32_t>(base_[i]);
        if (delta > 14) cr += static_cast<uint32_t>((delta - 12) * 3);
        if (kBands[i].watch_2g && nb_flag_[i]) cr += (i == 2) ? 45u : 28u;
        if (i == 2 && delta > 14) cr += 25u;  // 880M 2G sudden surge
        if (live_[i] >= 84) cr += 30u;
    }
    if (cr > 99) cr = 99;
    cell_risk_ = static_cast<uint8_t>(cr);

    // Space GPS sits near noise floor; strong local carrier (>44%) or big jump = spoof/jam
    uint8_t gmax = (live_[6] > live_[7]) ? live_[6] : live_[7];
    uint8_t gbase = (base_[6] > base_[7]) ? base_[6] : base_[7];
    int32_t gd = static_cast<int32_t>(gmax) - static_cast<int32_t>(gbase);
    uint32_t gr = 0;
    if (gmax > 44) gr += static_cast<uint32_t>((gmax - 42) * 3);
    if (gd > 16) gr += static_cast<uint32_t>((gd - 14) * 2);
    if (gr > 99) gr = 99;
    gnss_risk_ = static_cast<uint8_t>(gr);

    if ((cell_risk_ >= 55 || gnss_risk_ >= 45) && !auto_logged_alert_) {
        auto_logged_alert_ = true;
        save_csv(cell_risk_ >= 55 ? "STINGRAY_ALERT" : "GPS_SPOOF_ALERT");
    }
}

void CellWatchView::on_spectrum(const ChannelSpectrum* sp) {
    if (!sp) return;
    if (++dwell_ < 3) return;

    // Correct FFT bin layout in Mayhem: bin 0 = DC; 4..96 = +freq; 160..252 = -freq
    uint8_t mx = 0;
    uint32_t sum = 0;
    uint32_t cnt = 0;
    for (size_t i = 4; i < 96; ++i) {
        const uint8_t v = sp->db[i];
        if (v > mx) mx = v;
        sum += v;
        cnt++;
    }
    for (size_t i = 160; i < 252; ++i) {
        const uint8_t v = sp->db[i];
        if (v > mx) mx = v;
        sum += v;
        cnt++;
    }
    const uint8_t avg = (cnt > 0) ? static_cast<uint8_t>(sum / cnt) : 0;
    // 5 spectrum counts == 1 dB in SpectrumCollector
    const uint8_t par_db = (mx > avg) ? static_cast<uint8_t>((mx - avg) / 5u) : 0;

    // Hardware-calibrated on HackRF R9 (LNA24/VGA20): quiet air ~85..105 -> 10..18%, strong TX ~180..240 -> 65..99%
    int32_t pct = ((static_cast<int32_t>(mx) - 80) * 100) / 155;
    if (pct < 4) pct = 4;
    if (pct > 99) pct = 99;
    const uint8_t p8 = static_cast<uint8_t>(pct);

    live_[scan_idx_] = p8;
    par_[scan_idx_] = par_db;
    // Sharp narrowband peak (>=12 dB above band avg) on 2G band = classic 200kHz GSM Stingray carrier!
    nb_flag_[scan_idx_] = (kBands[scan_idx_].watch_2g && par_db >= 12 && p8 >= 46);
    if (p8 > peak_[scan_idx_]) peak_[scan_idx_] = p8;
    if (learning_ && p8 > base_[scan_idx_]) base_[scan_idx_] = p8;

    recompute_risks();

    if (!held_) tune_ch((scan_idx_ + 1) % NUM_CH);
    else dwell_ = 2;
    refresh();
}

void CellWatchView::handoff_geiger() {
    ensure_directory(u"SETTINGS");
    const auto& sb = kBands[sel_idx_ % NUM_CH];
    File f{};
    if (!f.create(u"SETTINGS/GEIGER.TGT").is_valid()) {
        char line[64];
        std::snprintf(line, sizeof(line), "RF,%lld,%s\r\n",
                      static_cast<long long>(sb.freq_hz), sb.tag);
        f.write(line, std::strlen(line));
    }
    status_str_ = "LAUNCHING RF GEIGER ON BAND...";
    refresh();
    ui::request_deferred_app_launch("rf_geiger");
}

void CellWatchView::save_csv(const char* reason) {
    ensure_directory(u"LOGS");
    File f{};
    if (!f.append(u"LOGS/CELL_GNSS.CSV").is_valid()) {
        char sla[16] = "0", slo[16] = "0";
        if (has_live_gps_ || has_home_gps_) {
            fmt_deg(my_lat_, sla, sizeof(sla), 5);
            fmt_deg(my_lon_, slo, sizeof(slo), 5);
        }
        char row[192];
        std::snprintf(row, sizeof(row), "%s,%u,%u,%u,%u,%u,%u,%u,%u,%u,%u,%u,%s,%s\r\n",
                      reason,
                      static_cast<unsigned>(cell_risk_), static_cast<unsigned>(gnss_risk_),
                      static_cast<unsigned>(live_[0]), static_cast<unsigned>(live_[1]),
                      static_cast<unsigned>(live_[2]), static_cast<unsigned>(live_[3]),
                      static_cast<unsigned>(live_[4]), static_cast<unsigned>(live_[5]),
                      static_cast<unsigned>(live_[6]), static_cast<unsigned>(live_[7]),
                      static_cast<unsigned>(par_[2]), sla, slo);
        f.write(row, std::strlen(row));
        status_str_ = "SAVED -> /LOGS/CELL_GNSS.CSV";
    } else {
        status_str_ = "SD LOG WRITE ERROR";
    }
    refresh();
}

void CellWatchView::on_gps(const GPSPosDataMessage& msg) {
    if (msg.lat != 0.0f || msg.lon != 0.0f) {
        my_lat_ = msg.lat; my_lon_ = msg.lon; has_live_gps_ = true;
        refresh();
    }
}

void CellWatchView::on_tick_second() {
    if (learning_) {
        if (learn_sec_ > 1) learn_sec_--;
        else {
            learning_ = false;
            learn_sec_ = 0;
            save_baseline();
            status_str_ = "HOME BASE SAVED | WATCHING 8 BANDS";
        }
        refresh();
    }
}

void CellWatchView::refresh() {
    canvas.set_state(&live_, &base_, &peak_, &par_, &nb_flag_,
                     scan_idx_, sel_idx_,
                     cell_risk_, gnss_risk_, learning_, held_, saved_base_,
                     has_live_gps_ || has_home_gps_, has_live_gps_, my_lat_, my_lon_,
                     status_str_.c_str());
}

}  // namespace ui::external_app::cell_watch
