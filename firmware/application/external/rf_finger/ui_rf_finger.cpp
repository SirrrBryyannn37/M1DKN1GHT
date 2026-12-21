/*
 * M1DKN1GHT SigFinger RTX v1.7.1 - Calibrated 256-Bin Live FFT Signal Detective + Bench TX
 */
#include "ui_rf_finger.hpp"

#include "baseband_api.hpp"
#include "portapack.hpp"
#include "radio.hpp"
#include "ui_font_fixed_5x8.hpp"

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <cstring>

using namespace portapack;

namespace ui::external_app::rf_finger {

static constexpr int64_t kPresets[7] = {
    315000000LL, 433920000LL, 462562500LL, 906875000LL, 915000000LL, 2437000000LL, 5800000000LL
};

static const char* tx_mode_str(uint8_t m) {
    if (m == 0) return "CW";
    if (m == 1) return "FM1K";
    return "AM1K";
}

static const char* ant_tip(int64_t f) {
    if (f < 250000000LL) return "ANT: FULL LONG WHIP";
    if (f < 600000000LL) return "ANT: HALF WHIP (~6in)";
    if (f < 1500000000LL) return "ANT: SHORT WHIP (~3in)";
    return "ANT: TINY 1-2in STUB";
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

void FingerCanvas::paint(ui::Painter& painter) {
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
    const ui::Font& f8 = ui::Theme::getInstance()->fg_light->font;

    const ui::Color frame = tx_live_ ? red : cobalt;
    const ui::Color hbg = tx_live_ ? ui::Color(92, 14, 18) : navy;

    painter.fill_rectangle(r, bg);
    painter.draw_rectangle({r.left() + 2, r.top() + 2, r.width() - 4, r.height() - 4}, frame);
    painter.fill_rectangle({r.left() + 3, r.top() + 3, r.width() - 6, 17}, hbg);

    char hdr[48];
    std::snprintf(hdr, sizeof(hdr), "SIGNAL DETECTIVE %s | %s",
                  tx_live_ ? "TX LIVE!" : (armed_ ? "[ARMED]" : "[SAFE RX]"),
                  tx_mode_str(tx_mode_));
    painter.draw_string({r.left() + 7, r.top() + 7}, f5, tx_live_ ? red : ice, hbg, hdr);

    // Center Frequency + Antenna Length Tip (y=23..39)
    const long mhz = static_cast<long>(freq_hz_ / 1000000LL);
    const long khz = static_cast<long>((freq_hz_ % 1000000LL) / 1000LL);
    char fbuf[32];
    std::snprintf(fbuf, sizeof(fbuf), "%ld.%03ld MHz", mhz, khz);
    painter.draw_string({r.left() + 8, r.top() + 23}, f8, tx_live_ ? red : bright, bg, fbuf);
    painter.draw_string({r.left() + 124, r.top() + 27}, f5, green, bg, ant_tip(freq_hz_));

    // Live 112-Bin Auto-Scaled FFT Spectrum Scope + -6dB BW Calipers (y=42..114)
    const ui::Rect sbox{r.left() + 6, r.top() + 42, r.width() - 12, 72};
    painter.fill_rectangle(sbox, ui::Color(8, 13, 26));
    painter.draw_rectangle(sbox, tx_live_ ? red : border);

    for (int16_t gy = 1; gy <= 3; ++gy) {
        painter.fill_rectangle({sbox.left() + 1, static_cast<ui::Coord>(sbox.top() + gy * 18),
                                static_cast<ui::Dim>(sbox.width() - 2), 1}, ui::Color(14, 28, 56));
    }

    if (spec_ && pk_spec_) {
        if (!tx_live_ && bw_r_ > bw_l_ && snr_db_ >= 5) {
            const ui::Coord lx = static_cast<ui::Coord>(sbox.left() + 2 + bw_l_ * 2);
            const ui::Dim w = static_cast<ui::Dim>((bw_r_ - bw_l_ + 1) * 2);
            painter.fill_rectangle({lx, sbox.top() + 2, w, static_cast<ui::Dim>(sbox.height() - 4)},
                                   ui::Color(12, 34, 72));
        }
        for (size_t i = 0; i < BINS_DRAW; ++i) {
            const uint8_t lv = (*spec_)[i];
            const uint8_t pk = (*pk_spec_)[i];
            const int16_t lh = static_cast<int16_t>((static_cast<int32_t>(lv) * 64) / 100);
            const int16_t ph = static_cast<int16_t>((static_cast<int32_t>(pk) * 64) / 100);
            const ui::Coord x = static_cast<ui::Coord>(sbox.left() + 2 + i * 2);
            if (lh > 0) {
                const bool in_bw = (i >= bw_l_ && i <= bw_r_ && snr_db_ >= 5);
                const ui::Color c = tx_live_ ? red : (in_bw ? ice : cobalt);
                painter.fill_rectangle({x, static_cast<ui::Coord>(sbox.bottom() - 2 - lh), 2, lh}, c);
            }
            if (ph > lh + 1) {
                painter.fill_rectangle({x, static_cast<ui::Coord>(sbox.bottom() - 2 - ph), 2, 2}, bright);
            }
        }
        if (snr_db_ >= 5) {
            const ui::Coord px = static_cast<ui::Coord>(sbox.left() + 2 + peak_bin_ * 2);
            painter.fill_rectangle({px, sbox.top() + 2, 1, static_cast<ui::Dim>(sbox.height() - 4)}, green);
        }
    }

    // Frequency Axis Labels directly under scope (y=116..124)
    painter.draw_string({r.left() + 8, r.top() + 116}, f5, dim, bg, "-1.0MHz       CENTER       +1.0MHz");

    // Plain-English Signal Measurements Grid (y=127..167)
    const ui::Rect mcard{r.left() + 6, r.top() + 127, r.width() - 12, 40};
    painter.fill_rectangle(mcard, ui::Color(10, 16, 30));
    painter.draw_rectangle(mcard, border);

    char m1[48], m2[48];
    std::snprintf(m1, sizeof(m1), "WIDTH:%4lu kHz   SIGNAL:+%2u dB",
                  static_cast<unsigned long>(occ_bw_khz_), static_cast<unsigned>(snr_db_));
    std::snprintf(m2, sizeof(m2), "BUSY:  %3u%%      BURSTS:%3u",
                  static_cast<unsigned>(duty_pct_), static_cast<unsigned>(bursts_min_));
    painter.draw_string({mcard.left() + 6, mcard.top() + 5}, f5, ice, ui::Color(10, 16, 30), m1);
    painter.draw_string({mcard.left() + 6, mcard.top() + 21}, f5, bright, ui::Color(10, 16, 30), m2);

    // Plain-English "WHAT IS THIS SIGNAL?" Box (y=171..221)
    const ui::Rect ccard{r.left() + 6, r.top() + 171, r.width() - 12, 50};
    painter.fill_rectangle(ccard, navy);
    painter.draw_rectangle(ccard, snr_db_ >= 8 ? green : border);
    painter.draw_string({ccard.left() + 6, ccard.top() + 4}, f5, dim, navy, "WHAT IS THIS SIGNAL? (AUTO-ID):");
    painter.draw_string({ccard.left() + 6, ccard.top() + 18}, f5, snr_db_ >= 8 ? green : ice, navy, mod_cls_);
    painter.draw_string({ccard.left() + 6, ccard.top() + 33}, f5, bright, navy, likely_src_);

    // GPS + Guided Footer (y=225..250)
    char gline[64];
    if (has_gps_) {
        char la[14]{}, lo[14]{};
        fmt_deg(lat_, la, sizeof(la), 3);
        fmt_deg(lon_, lo, sizeof(lo), 3);
        std::snprintf(gline, sizeof(gline), "%s:%s,%s | WHEEL=TUNE", live_gps_ ? "GPS" : "HOM", la, lo);
    } else {
        std::snprintf(gline, sizeof(gline), "WHEEL=+/-100kHz | [BAND]=NEXT FREQ");
    }
    painter.draw_string({r.left() + 8, r.top() + 225}, f5, has_gps_ ? green : dim, bg, gline);
    painter.draw_string({r.left() + 8, r.top() + 239}, f5, err_ ? red : ice, bg, status_);
}

RfFingerView::RfFingerView(ui::NavigationView& nav) : nav_{nav} {
    add_children({&canvas, &btn_band, &btn_mode, &btn_tx, &btn_arm, &btn_log});

    btn_band.on_select = [this](ui::Button&) {
        if (tx_live_) stop_tx_to_rx("TX STOPPED FOR BAND CHANGE", false);
        preset_ = static_cast<uint8_t>((preset_ + 1u) % 7u);
        freq_hz_ = kPresets[preset_];
        reset_metrics();
        receiver_model.set_target_frequency(freq_hz_);
        status_err_ = false;
        status_str_ = "TUNED PRESET | PRESS REMOTE TO ID";
        refresh();
    };
    btn_mode.on_select = [this](ui::Button&) {
        if (tx_live_) stop_tx_to_rx("TX STOPPED FOR MODE SWITCH", false);
        tx_mode_ = static_cast<uint8_t>((tx_mode_ + 1u) % 3u);
        update_buttons();
        status_err_ = false;
        status_str_ = std::string("BENCH TX -> ") + tx_mode_str(tx_mode_);
        refresh();
    };
    btn_tx.on_select = [this](ui::Button&) {
        if (tx_live_) stop_tx_to_rx("TX STOPPED -> BACK TO LIVE FFT", false);
        else start_tx();
    };
    btn_arm.on_select = [this](ui::Button&) { toggle_arm(); };
    btn_log.on_select = [this](ui::Button&) { save_csv(); };

    load_home_gps();
    update_buttons();
    enter_rx();
}

RfFingerView::~RfFingerView() {
    baseband::spectrum_streaming_stop();
    transmitter_model.disable();
    receiver_model.disable();
    baseband::shutdown();
}

void RfFingerView::focus() { btn_band.focus(); }

bool RfFingerView::on_encoder(const ui::EncoderEvent delta) {
    if (tx_live_) stop_tx_to_rx("TX STOPPED FOR TUNE", false);
    freq_hz_ += static_cast<int64_t>(delta) * 100000LL;
    if (freq_hz_ < 10000000LL) freq_hz_ = 10000000LL;
    if (freq_hz_ > 5900000000LL) freq_hz_ = 5900000000LL;
    reset_metrics();
    receiver_model.set_target_frequency(freq_hz_);
    refresh();
    return true;
}

void RfFingerView::load_home_gps() {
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

void RfFingerView::reset_metrics() {
    spec_.fill(0);
    pk_spec_.fill(0);
    occ_bw_khz_ = 0;
    snr_db_ = 0;
    duty_pct_ = 0;
    active_frames_ = 0;
    total_frames_ = 0;
    burst_edges_ = 0;
    prev_active_ = false;
    mod_cls_ = "LISTENING FOR RF SPIKES...";
    likely_src_ = "PRESS A REMOTE OR TAP [BAND]";
}

void RfFingerView::enter_rx() {
    baseband::spectrum_streaming_stop();
    transmitter_model.disable();
    receiver_model.disable();
    baseband::shutdown();
    tx_live_ = false;
    fifo_ = nullptr;

    baseband::run_image(portapack::spi_flash::image_tag_capture);
    receiver_model.set_modulation(ReceiverModel::Mode::Capture);
    receiver_model.set_sampling_rate(8000000);
    receiver_model.set_baseband_bandwidth(2500000);
    receiver_model.set_lna(24);
    receiver_model.set_vga(20);
    receiver_model.set_rf_amp(false);
    receiver_model.set_target_frequency(freq_hz_);
    baseband::set_sample_rate(2000000, OversampleRate::x4);
    receiver_model.enable();
    baseband::spectrum_streaming_start();
    update_buttons();
    refresh();
}

void RfFingerView::start_tx() {
    const auto blk = radio::tx_block_reason(freq_hz_);
    if (blk != radio::ghost::Block::None) {
        status_err_ = true;
        if (blk == radio::ghost::Block::ProtectedBand) status_str_ = "BLOCKED BY BANDGUARD";
        else if (blk == radio::ghost::Block::DutyTimeout) status_str_ = "BLOCKED: 60s COOLDOWN";
        else status_str_ = "SAFE LOCKED -> TAP [ARM?] FIRST";
        refresh();
        return;
    }

    baseband::spectrum_streaming_stop();
    receiver_model.disable();
    baseband::shutdown();
    fifo_ = nullptr;

    baseband::run_image(portapack::spi_flash::image_tag_siggen);
    const uint8_t gain = std::min<uint8_t>(14, radio::tx_gain_clamp_db());
    transmitter_model.set_target_frequency(freq_hz_);
    transmitter_model.set_sampling_rate(1536000);
    transmitter_model.set_baseband_bandwidth(1750000);
    transmitter_model.set_channel_bandwidth(12500);
    transmitter_model.set_tx_gain(gain);
    transmitter_model.set_rf_amp(false);
    transmitter_model.enable();

    if (!radio::tx_active()) {
        stop_tx_to_rx("TX REFUSED BY INTERLOCK", true);
        return;
    }

    uint32_t mod = (tx_mode_ == 0) ? 0u : ((tx_mode_ == 1) ? 1u : 5u);
    baseband::set_siggen_tone(1000);
    baseband::set_siggen_config(10000, (mod << 4), 0);
    tx_live_ = true;
    status_err_ = false;
    status_str_ = std::string("SENDING ") + tx_mode_str(tx_mode_) + " BENCH TEST";
    update_buttons();
    refresh();
}

void RfFingerView::stop_tx_to_rx(const char* msg, bool err) {
    status_str_ = msg;
    status_err_ = err;
    enter_rx();
}

void RfFingerView::toggle_arm() {
    if (tx_live_) stop_tx_to_rx("DISARMED -> TX STOPPED", false);
    if (radio::tx_armed()) {
        radio::tx_disarm();
        status_err_ = false;
        status_str_ = "DISARMED -> SAFE LISTEN ONLY";
    } else if (!radio::tx_flag_present()) {
        status_err_ = true;
        status_str_ = "NEED /SETTINGS/TX_ARM.FLAG";
    } else {
        radio::tx_arm();
        status_err_ = !radio::tx_armed();
        status_str_ = radio::tx_armed() ? "TX ARMED -> TAP [TX] FOR ISM" : "ARM REFUSED";
    }
    update_buttons();
    refresh();
}

void RfFingerView::classify_signal() {
    if (snr_db_ < 8) {
        mod_cls_ = "QUIET AIR (NO SIGNAL HERE)";
        likely_src_ = "PRESS KEYFOB OR TAP [BAND] TO HUNT";
        return;
    }
    if (occ_bw_khz_ <= 48) {
        if (duty_pct_ >= 65) {
            mod_cls_ = "STEADY VOICE / CARRIER (FM/CW)";
            likely_src_ = "TRY: Voice Scan or RF Geiger";
        } else {
            mod_cls_ = "PULSED REMOTE BURST (OOK/ASK)";
            likely_src_ = "KEYFOB/PLUG -> TRY: AutoSnatch!";
        }
    } else if (occ_bw_khz_ <= 260) {
        if (freq_hz_ >= 902000000LL && freq_hz_ <= 928000000LL) {
            mod_cls_ = "LORA CHIRP / SMART-HOME MESH";
            likely_src_ = "MESHTASTIC/ZWAVE -> TRY: IoT Matrix";
        } else {
            mod_cls_ = "DIGITAL PACKET (2-FSK / GFSK)";
            likely_src_ = "TIRE/WEATHER -> TRY: FSK/TPMS RTX";
        }
    } else if (occ_bw_khz_ <= 1100) {
        mod_cls_ = "WIDE DIGITAL / BLE / DRONE RC";
        likely_src_ = "TRY: Wardrive BLE or Drone Watch";
    } else {
        mod_cls_ = "WIDEBAND WIFI / HIDDEN VIDEO";
        likely_src_ = "TRY: Wi-Fi Cams or Analog CCTV!";
    }
}

void RfFingerView::on_spectrum(const ChannelSpectrum* sp) {
    if (!sp) return;
    // Proper FFT-shifted layout: screen x=0..111 maps -Fs/2 .. DC .. +Fs/2 (bin 128..255, 0..127)
    uint32_t sum = 0;
    uint8_t mx = 0;
    uint8_t mx_idx = 56;

    for (size_t i = 0; i < BINS_DRAW; ++i) {
        const size_t s0 = 16 + i * 2;
        const size_t b0 = (s0 + 128u) & 255u;
        const size_t b1 = (s0 + 129u) & 255u;
        // Skip DC spike bins (0..2, 254..255) by interpolating adjacent bin
        auto safe_db = [&](size_t b) -> uint8_t {
            if (b <= 2 || b >= 254) return static_cast<uint8_t>((sp->db[4] + sp->db[252]) / 2u);
            return sp->db[b];
        };
        uint8_t raw = std::max(safe_db(b0), safe_db(b1));
        int32_t p = ((static_cast<int32_t>(raw) - 80) * 100) / 155;
        if (p < 4) p = 4;
        if (p > 99) p = 99;
        uint8_t v = static_cast<uint8_t>(p);
        spec_[i] = v;
        if (v > pk_spec_[i]) pk_spec_[i] = v;
        else if (pk_spec_[i] > 2) pk_spec_[i]--;
        sum += v;
        if (v > mx) { mx = v; mx_idx = static_cast<uint8_t>(i); }
    }

    // Compare peak against local neighboring baseline (+/-10..22 bins) so filter tilt never false-triggers!
    uint32_t loc_sum = 0;
    uint32_t loc_cnt = 0;
    for (int d = -22; d <= 22; ++d) {
        if (d > -8 && d < 8) continue;
        int idx = static_cast<int>(mx_idx) + d;
        if (idx >= 0 && idx < static_cast<int>(BINS_DRAW)) {
            loc_sum += spec_[static_cast<size_t>(idx)];
            loc_cnt++;
        }
    }
    const uint8_t floor_v = (loc_cnt > 0) ? static_cast<uint8_t>(loc_sum / loc_cnt) : static_cast<uint8_t>(sum / BINS_DRAW);
    const uint8_t snr = (mx > floor_v + 6u) ? static_cast<uint8_t>(((mx - floor_v) * 3u) / 5u) : 0u;
    snr_db_ = snr;
    peak_bin_ = mx_idx;

    const uint8_t gate = static_cast<uint8_t>(std::max<int>(floor_v + 10, static_cast<int>(mx) - 10));
    uint8_t l = mx_idx, rr = mx_idx;
    if (snr >= 8) {
        while (l > 0 && spec_[l - 1] >= gate) l--;
        while (static_cast<size_t>(rr + 1) < BINS_DRAW && spec_[rr + 1] >= gate) rr++;
    }
    bw_l_ = l;
    bw_r_ = rr;
    occ_bw_khz_ = (snr >= 8) ? static_cast<uint32_t>((rr - l + 1) * 18u) : 0u;

    total_frames_++;
    const bool act = (snr >= 8);
    if (act) active_frames_++;
    if (act && !prev_active_) burst_edges_++;
    prev_active_ = act;
    if (total_frames_ >= 120) {
        total_frames_ /= 2;
        active_frames_ /= 2;
        burst_edges_ /= 2;
    }
    duty_pct_ = (total_frames_ > 0) ? static_cast<uint8_t>((static_cast<uint32_t>(active_frames_) * 100u) / total_frames_) : 0;

    classify_signal();
    refresh();
}

void RfFingerView::save_csv() {
    ensure_directory(u"LOGS");
    File f{};
    if (!f.append(u"LOGS/FINGERPRINTS.CSV").is_valid()) {
        char sla[16] = "0", slo[16] = "0";
        if (has_live_gps_ || has_home_gps_) {
            fmt_deg(my_lat_, sla, sizeof(sla), 5);
            fmt_deg(my_lon_, slo, sizeof(slo), 5);
        }
        char row[144];
        std::snprintf(row, sizeof(row), "%ld,%lu,%u,%u,%s,%s,%s,%s\r\n",
                      static_cast<long>(freq_hz_),
                      static_cast<unsigned long>(occ_bw_khz_),
                      static_cast<unsigned>(snr_db_),
                      static_cast<unsigned>(duty_pct_),
                      mod_cls_, likely_src_, sla, slo);
        f.write(row, std::strlen(row));
        status_err_ = false;
        status_str_ = "SAVED -> /LOGS/FINGERPRINTS.CSV";
    } else {
        status_err_ = true;
        status_str_ = "SD WRITE ERROR";
    }
    refresh();
}

void RfFingerView::on_gps(const GPSPosDataMessage& msg) {
    if (msg.lat != 0.0f || msg.lon != 0.0f) {
        my_lat_ = msg.lat; my_lon_ = msg.lon; has_live_gps_ = true;
        refresh();
    }
}

void RfFingerView::update_buttons() {
    btn_mode.set_text(std::string("M:") + tx_mode_str(tx_mode_));
    btn_tx.set_text(tx_live_ ? "STOP" : "TX");
    btn_arm.set_text(radio::tx_armed() ? "SAFE" : "ARM?");
}

void RfFingerView::refresh() {
    canvas.set_state(freq_hz_, tx_live_, radio::tx_armed(), tx_mode_,
                     &spec_, &pk_spec_,
                     occ_bw_khz_, snr_db_, duty_pct_, burst_edges_,
                     peak_bin_, bw_l_, bw_r_,
                     mod_cls_, likely_src_,
                     has_live_gps_ || has_home_gps_, has_live_gps_, my_lat_, my_lon_,
                     status_str_.c_str(), status_err_);
}

}  // namespace ui::external_app::rf_finger
