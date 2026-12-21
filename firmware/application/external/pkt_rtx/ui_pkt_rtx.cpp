/*
 * M1DKN1GHT Packet RTX - Multi-Protocol POCSAG / 2-Tone / CW / AFSK 2-Way Lab Transceiver
 */
#include "ui_pkt_rtx.hpp"

#include "audio.hpp"
#include "baseband_api.hpp"
#include "file.hpp"
#include "portapack.hpp"
#include "portapack_shared_memory.hpp"
#include "radio.hpp"
#include "ui_font_fixed_5x8.hpp"

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <vector>

using namespace portapack;

namespace ui::external_app::pkt_rtx {

static constexpr uint32_t kToneSampleRate = 1536000u;

static constexpr int64_t kBands[5] = {
    433920000LL,  // ISM 433.92 MHz (safe lab default)
    915000000LL,  // ISM 915.00 MHz
    144390000LL,  // 2m APRS / Packet
    462562500LL,  // FRS Ch 1 (tone/CW test)
    929612500LL,  // 929 MHz POCSAG bench
};

static const char* band_name(size_t i) {
    if (i == 0) return "433M";
    if (i == 1) return "915M";
    if (i == 2) return "144M";
    if (i == 3) return "462M";
    return "929M";
}

static const char* mode_name(PktMode m) {
    if (m == PktMode::POCSAG) return "POCSAG 1200";
    if (m == PktMode::TONE) return "2-TONE/DTMF";
    if (m == PktMode::CW) return "CW MORSE";
    return "AFSK 1200";
}

static const char* mode_btn(PktMode m) {
    if (m == PktMode::POCSAG) return "POCSG";
    if (m == PktMode::TONE) return "TONE";
    if (m == PktMode::CW) return "CW";
    return "AFSK";
}

static uint32_t hz_to_tone_delta(uint32_t hz) {
    if (hz == 0) return 0;
    return static_cast<uint32_t>((static_cast<uint64_t>(hz) << 32) / kToneSampleRate);
}

static uint32_t ms_to_tone_samps(uint32_t ms) {
    return static_cast<uint32_t>((static_cast<uint64_t>(ms) * kToneSampleRate) / 1000ULL);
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

void PktRtxCanvas::paint(ui::Painter& painter) {
    const auto r = screen_rect();
    const ui::Color bg{10, 10, 14};
    const ui::Color hdr{24, 18, 12};
    const ui::Color card{18, 18, 24};
    const ui::Color gold{92, 212, 255};
    const ui::Color amber{232, 128, 0};
    const ui::Color red{255, 68, 52};
    const ui::Color grn{0, 224, 128};
    const ui::Color cyan{80, 224, 255};
    const ui::Color dim{120, 120, 134};

    painter.fill_rectangle(r, bg);

    // Header (y=0..22)
    const ui::Color hbg = tx_live_ ? ui::Color{92, 16, 16} : hdr;
    painter.fill_rectangle({r.left(), r.top(), r.width(), 22}, hbg);
    painter.draw_hline({r.left(), r.top() + 22}, r.width(), tx_live_ ? red : amber);

    char top[36];
    const int32_t mhz = static_cast<int32_t>(freq_hz_ / 1000000LL);
    const int32_t khz = static_cast<int32_t>((freq_hz_ % 1000000LL) / 1000LL);
    std::snprintf(top, sizeof(top), "%s %ld.%03ldM",
                  tx_live_ ? "TX!" : "RX ",
                  static_cast<long>(mhz), static_cast<long>(khz));
    painter.draw_string({r.left() + 6, r.top() + 7}, ui::font::fixed_5x8,
                        tx_live_ ? red : gold, hbg, top);
    painter.draw_string({r.left() + 186, r.top() + 7}, ui::font::fixed_5x8,
                        armed_ ? red : grn, hbg, armed_ ? "[ARMED]" : "[SAFE]");

    // Mode & Telemetry Card (y=26..102)
    painter.fill_rectangle({r.left() + 4, r.top() + 26, 232, 74}, card);
    painter.draw_rectangle({r.left() + 4, r.top() + 26, 232, 74}, amber);

    char m1[48], m2[48], m3[56];
    std::snprintf(m1, sizeof(m1), "MODE: %-11s RX:%lu TX:%lu",
                  mode_name(mode_),
                  static_cast<unsigned long>(rx_cnt_),
                  static_cast<unsigned long>(tx_cnt_));
    if (mode_ == PktMode::POCSAG) {
        std::snprintf(m2, sizeof(m2), "TX RIC: %07lu  MSG:M1DK-LAB",
                      static_cast<unsigned long>(target_ric_));
    } else if (mode_ == PktMode::TONE) {
        std::snprintf(m2, sizeof(m2), "TX TONES: A=%luHz B=%luHz",
                      static_cast<unsigned long>(tone_a_hz_),
                      static_cast<unsigned long>(tone_b_hz_));
    } else if (mode_ == PktMode::CW) {
        std::snprintf(m2, sizeof(m2), "TX CW: VVV LAB (800Hz) R:%ddB",
                      static_cast<int>(rssi_db_));
    } else {
        std::snprintf(m2, sizeof(m2), "TX AFSK: BELL-202 1200b LAB");
    }
    if (has_gps_) {
        char sla[14]{}, slo[14]{};
        fmt_deg(lat_, sla, sizeof(sla), 3);
        fmt_deg(lon_, slo, sizeof(slo), 3);
        std::snprintf(m3, sizeof(m3), "%s:%s,%s -> PKT_RTX_GPS",
                      live_gps_ ? "GPS" : "HOM", sla, slo);
    } else {
        std::snprintf(m3, sizeof(m3), "GPS: WAITING (UART/gotgps/HOME)");
    }

    painter.draw_string({r.left() + 10, r.top() + 33}, ui::font::fixed_5x8, gold, card, m1);
    painter.draw_string({r.left() + 10, r.top() + 49}, ui::font::fixed_5x8, cyan, card, m2);
    painter.draw_string({r.left() + 10, r.top() + 65}, ui::font::fixed_5x8, has_gps_ ? grn : dim, card, m3);
    painter.draw_string({r.left() + 10, r.top() + 81}, ui::font::fixed_5x8, amber, card,
                        "WHEEL=+/-12.5k | ECHO=COPY LAST RX");

    // Live RX/TX Traffic Feed (y=106..234)
    painter.fill_rectangle({r.left() + 4, r.top() + 106, 232, 128}, ui::Color{10, 16, 30});
    painter.draw_rectangle({r.left() + 4, r.top() + 106, 232, 128}, dim);
    painter.draw_string({r.left() + 10, r.top() + 111}, ui::font::fixed_5x8, gold, ui::Color{10, 16, 30},
                        "LIVE RX / TX PACKET LOG:");

    if (log_ && log_cnt_ > 0) {
        for (size_t i = 0; i < log_cnt_ && i < MAX_LOG; ++i) {
            const int16_t ly = static_cast<int16_t>(r.top() + 126 + i * 17);
            const char* ln = (*log_)[i].line;
            const ui::Color lc = (ln[0] == 'T' && ln[1] == 'X') ? red : grn;
            painter.draw_string({r.left() + 10, ly}, ui::font::fixed_5x8, lc, ui::Color{10, 16, 30}, ln);
        }
    } else {
        painter.draw_string({r.left() + 10, r.top() + 148}, ui::font::fixed_5x8, dim, ui::Color{10, 16, 30},
                            "LISTENING ON TUNED FREQUENCY...");
        painter.draw_string({r.left() + 10, r.top() + 166}, ui::font::fixed_5x8, dim, ui::Color{10, 16, 30},
                            "TAP [TX!] TO SEND LAB PACKET");
    }

    // Status strip (y=240..258)
    const ui::Color sbg = err_ ? ui::Color{68, 16, 16} : ui::Color{18, 22, 26};
    painter.fill_rectangle({r.left() + 4, r.top() + 240, 232, 18}, sbg);
    painter.draw_string({r.left() + 8, r.top() + 245}, ui::font::fixed_5x8,
                        err_ ? red : (tx_live_ ? gold : cyan), sbg, msg_);
}

PktRtxView::PktRtxView(ui::NavigationView& nav) : nav_{nav} {
    add_children({&canvas, &btn_mode, &btn_band, &btn_tx, &btn_echo, &btn_clr});

    btn_mode.on_select = [this](ui::Button&) {
        uint8_t nm = (static_cast<uint8_t>(mode_) + 1u) % 4u;
        mode_ = static_cast<PktMode>(nm);
        btn_mode.set_text(mode_btn(mode_));
        enter_rx();
    };
    btn_band.on_select = [this](ui::Button&) {
        band_idx_ = (band_idx_ + 1u) % 5u;
        freq_hz_ = kBands[band_idx_];
        btn_band.set_text(band_name(band_idx_));
        enter_rx();
    };
    btn_tx.on_select = [this](ui::Button&) {
        if (tx_live_) enter_rx();
        else start_tx();
    };
    btn_echo.on_select = [this](ui::Button&) {
        if (mode_ == PktMode::POCSAG) {
            target_ric_ = last_rx_ric_;
            msg_ = "ECHO: COPIED LAST RX RIC!";
        } else if (mode_ == PktMode::TONE && last_rx_tone_ >= 250 && last_rx_tone_ <= 3200) {
            tone_b_hz_ = tone_a_hz_;
            tone_a_hz_ = last_rx_tone_;
            msg_ = "ECHO: COPIED LAST RX TONE!";
        } else {
            msg_ = "ECHO READY FOR NEXT RX HIT";
        }
        err_ = false;
        refresh();
    };
    btn_clr.on_select = [this](ui::Button&) {
        log_cnt_ = 0;
        rx_cnt_ = 0;
        err_ = false;
        msg_ = "LOG CLEARED";
        refresh();
    };

    load_home_gps();
    audio::set_rate(audio::Rate::Hz_24000);
    audio::output::start();
    audio::output::mute();
    enter_rx();
}

PktRtxView::~PktRtxView() {
    audio::output::stop();
    stop_radio();
}

void PktRtxView::focus() { btn_tx.focus(); }

bool PktRtxView::on_encoder(const ui::EncoderEvent delta) {
    if (tx_live_) return true;
    freq_hz_ += (delta > 0 ? 12500LL : -12500LL);
    if (freq_hz_ < 25000000LL) freq_hz_ = 25000000LL;
    if (freq_hz_ > 1500000000LL) freq_hz_ = 1500000000LL;
    receiver_model.set_target_frequency(freq_hz_);
    refresh();
    return true;
}

void PktRtxView::load_home_gps() {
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
                    my_lat_ = la;
                    my_lon_ = lo;
                    has_home_gps_ = true;
                }
            }
        }
    }
}

void PktRtxView::push_log(const char* text) {
    for (size_t i = MAX_LOG - 1; i > 0; --i) log_[i] = log_[i - 1];
    std::snprintf(log_[0].line, sizeof(log_[0].line), "%.36s", text);
    if (log_cnt_ < MAX_LOG) log_cnt_++;
}

void PktRtxView::log_csv(const char* kind, const char* info) {
    ensure_directory(u"LOGS");
    File f{};
    if (!f.append(u"LOGS/PKT_RTX_GPS.CSV").is_valid()) {
        char sla[16] = "0", slo[16] = "0";
        if (has_live_gps_ || has_home_gps_) {
            fmt_deg(my_lat_, sla, sizeof(sla), 5);
            fmt_deg(my_lon_, slo, sizeof(slo), 5);
        }
        char row[110];
        std::snprintf(row, sizeof(row), "%s,%ld,%s,%s,%s\r\n",
                      kind, static_cast<long>(freq_hz_), info, sla, slo);
        f.write(row, std::strlen(row));
    }
}

void PktRtxView::stop_radio() {
    if (tx_live_) {
        baseband::kill_tone();
        baseband::kill_afsk();
        tx_live_ = false;
    }
    audio::output::mute();
    receiver_model.disable();
    transmitter_model.disable();
    baseband::shutdown();
}

void PktRtxView::enter_rx() {
    stop_radio();
    btn_tx.set_text("TX!");
    receiver_model.set_lna(32);
    receiver_model.set_vga(24);
    receiver_model.set_rf_amp(false);

    if (mode_ == PktMode::POCSAG) {
        baseband::run_image(portapack::spi_flash::image_tag_pocsag2);
        receiver_model.set_modulation(ReceiverModel::Mode::NarrowbandFMAudio);
        receiver_model.set_sampling_rate(3072000);
        receiver_model.set_baseband_bandwidth(1750000);
        receiver_model.set_target_frequency(freq_hz_);
        baseband::set_pocsag(-1);
        receiver_model.enable();
        msg_ = "POCSAG RX LIVE (AUTO 512/1200/2400)";
    } else if (mode_ == PktMode::TONE) {
        baseband::run_image(portapack::spi_flash::image_tag_tonedetect);
        receiver_model.set_modulation(ReceiverModel::Mode::NarrowbandFMAudio);
        receiver_model.set_sampling_rate(3072000);
        receiver_model.set_baseband_bandwidth(1750000);
        receiver_model.set_target_frequency(freq_hz_);
        baseband::set_tonedetect_config(20, 0);
        receiver_model.enable();
        msg_ = "2-TONE RX LIVE -> ECHO COPIES HZ";
    } else if (mode_ == PktMode::CW) {
        baseband::run_image(portapack::spi_flash::image_tag_nfm_audio);
        receiver_model.set_modulation(ReceiverModel::Mode::NarrowbandFMAudio);
        receiver_model.set_sampling_rate(3072000);
        receiver_model.set_baseband_bandwidth(1750000);
        receiver_model.set_target_frequency(freq_hz_);
        receiver_model.enable();
        audio::output::unmute();
        msg_ = "CW MONITOR LIVE -> TX SENDS VVV";
    } else {
        baseband::run_image(portapack::spi_flash::image_tag_afsk_rx);
        receiver_model.set_modulation(ReceiverModel::Mode::NarrowbandFMAudio);
        receiver_model.set_sampling_rate(3072000);
        receiver_model.set_baseband_bandwidth(1750000);
        receiver_model.set_target_frequency(freq_hz_);
        baseband::set_afsk(1200, 8, 0, false);
        receiver_model.enable();
        msg_ = "AFSK 1200 RX LIVE -> TX BELL-202";
    }
    err_ = false;
    refresh();
}

void PktRtxView::start_tx() {
    if (!radio::tx_armed()) {
        err_ = true;
        msg_ = "TX LOCKED [SAFE] - ARM IN HUB/BAR";
        refresh();
        return;
    }
    if (radio::tx_band_class(freq_hz_) == radio::ghost::Band::Protected) {
        err_ = true;
        msg_ = "BLOCKED BY BANDGUARD (PROTECTED)";
        refresh();
        return;
    }

    stop_radio();
    transmitter_model.set_target_frequency(freq_hz_);
    transmitter_model.set_rf_amp(false);
    transmitter_model.set_tx_gain(20);
    transmitter_model.set_baseband_bandwidth(1750000);

    if (mode_ == PktMode::POCSAG) {
        baseband::run_image(portapack::spi_flash::image_tag_fsktx);
        transmitter_model.set_sampling_rate(2280000);
        std::vector<uint32_t> cw;
        pocsag::pocsag_encode(pocsag::MessageType::ALPHANUMERIC, bch_code_, 0,
                              "M1DKN1GHT LAB", target_ric_, cw);
        uint8_t* dst = shared_memory.bb_data.data;
        size_t bi = 0;
        for (size_t i = 0; i < cw.size() && (bi + 4) < 512; ++i) {
            uint32_t w = ~cw[i];
            dst[bi++] = static_cast<uint8_t>((w >> 24) & 0xFF);
            dst[bi++] = static_cast<uint8_t>((w >> 16) & 0xFF);
            dst[bi++] = static_cast<uint8_t>((w >> 8) & 0xFF);
            dst[bi++] = static_cast<uint8_t>(w & 0xFF);
        }
        transmitter_model.enable();
        baseband::set_fsk_data(static_cast<uint32_t>(bi * 8), 2280000u / 1200u, 4500u, 64u);
        char lb[38];
        std::snprintf(lb, sizeof(lb), "TX POCSAG #%07lu (1200b)", static_cast<unsigned long>(target_ric_));
        push_log(lb);
        log_csv("TX_POCSAG", lb);
        msg_ = "TX POCSAG 1200 LAB PAGE...";
    } else if (mode_ == PktMode::TONE) {
        baseband::run_image(portapack::spi_flash::image_tag_tones);
        transmitter_model.set_sampling_rate(kToneSampleRate);
        auto& td = shared_memory.bb_data.tones_data;
        std::memset(&td, 0, sizeof(td));
        td.tone_defs[0].delta = hz_to_tone_delta(tone_a_hz_);
        td.tone_defs[0].duration = ms_to_tone_samps(600);
        td.tone_defs[1].delta = hz_to_tone_delta(tone_b_hz_);
        td.tone_defs[1].duration = ms_to_tone_samps(900);
        td.silence = ms_to_tone_samps(120);
        td.message[0] = 0;
        td.message[1] = 255;
        td.message[2] = 1;
        transmitter_model.enable();
        baseband::set_tones_config(12500, 0, 3, false, false);
        char lb[38];
        std::snprintf(lb, sizeof(lb), "TX 2-TONE %lu/%luHz",
                      static_cast<unsigned long>(tone_a_hz_), static_cast<unsigned long>(tone_b_hz_));
        push_log(lb);
        log_csv("TX_TONE", lb);
        msg_ = "TX 2-TONE LAB BURST...";
    } else if (mode_ == PktMode::CW) {
        baseband::run_image(portapack::spi_flash::image_tag_tones);
        transmitter_model.set_sampling_rate(kToneSampleRate);
        auto& td = shared_memory.bb_data.tones_data;
        std::memset(&td, 0, sizeof(td));
        // Dit=80ms, Dah=240ms at 800 Hz -> "V V" (...- ...-)
        td.tone_defs[0].delta = hz_to_tone_delta(800);
        td.tone_defs[0].duration = ms_to_tone_samps(80);
        td.tone_defs[1].delta = hz_to_tone_delta(800);
        td.tone_defs[1].duration = ms_to_tone_samps(240);
        td.silence = ms_to_tone_samps(80);
        static constexpr uint8_t kSeq[16] = {
            0, 255, 0, 255, 0, 255, 1, 255, 255,
            0, 255, 0, 255, 0, 255, 1
        };
        for (size_t i = 0; i < 16; ++i) td.message[i] = kSeq[i];
        transmitter_model.enable();
        baseband::set_tones_config(12500, 0, 16, false, false);
        push_log("TX CW: V V (800Hz FM)");
        log_csv("TX_CW", "VV_800HZ");
        msg_ = "TX CW MORSE BEACON...";
    } else {
        baseband::run_image(portapack::spi_flash::image_tag_afsk);
        transmitter_model.set_sampling_rate(1536000);
        uint8_t* dst = shared_memory.bb_data.data;
        const char* txt = "M1DKN1GHT-LAB\r\n";
        size_t len = std::strlen(txt);
        for (size_t i = 0; i < len; ++i) dst[i] = static_cast<uint8_t>(txt[i]);
        // Bell-202: mark=1200Hz, space=2200Hz @ 1536000 Hz sample rate
        const uint32_t spb = 1536000u / 1200u;
        const uint32_t mark = hz_to_tone_delta(1200);
        const uint32_t space = hz_to_tone_delta(2200);
        transmitter_model.enable();
        baseband::set_afsk_data(spb, mark, space, 2, 12500, static_cast<uint8_t>(len));
        push_log("TX AFSK 1200: M1DKN1GHT");
        log_csv("TX_AFSK", "M1DKN1GHT-LAB");
        msg_ = "TX AFSK BELL-202 PACKET...";
    }

    tx_live_ = true;
    tx_cnt_++;
    btn_tx.set_text("STOP");
    err_ = false;
    refresh();
}

void PktRtxView::on_tx_progress(bool done) {
    if (done && tx_live_) {
        enter_rx();
        msg_ = "TX COMPLETE -> RX LIVE";
        refresh();
    }
}

void PktRtxView::on_pocsag(const POCSAGPacketMessage* msg) {
    if (mode_ != PktMode::POCSAG || tx_live_) return;
    rx_cnt_++;
    uint32_t found_ric = 0;
    for (size_t i = 0; i < 16; ++i) {
        const uint32_t cw = msg->packet[i];
        if ((cw & 0x80000000u) == 0 && cw != 0x7A89C197u && cw != 0) {
            found_ric = (((cw >> 13) & 0x3FFFFu) << 3) | static_cast<uint32_t>(i >> 1);
            break;
        }
    }
    if (found_ric > 0) {
        last_rx_ric_ = found_ric;
        char lb[38];
        std::snprintf(lb, sizeof(lb), "RX POCSAG #%07lu %ub",
                      static_cast<unsigned long>(found_ric),
                      static_cast<unsigned>(msg->packet.bitrate()));
        push_log(lb);
        log_csv("RX_POCSAG", lb);
        msg_ = "CAPTURED POCSAG -> TAP ECHO+TX!";
        refresh();
    }
}

void PktRtxView::on_tone(const ToneDetectDataMessage* msg) {
    if (mode_ != PktMode::TONE || tx_live_) return;
    if (msg->freq_hz >= 250 && msg->freq_hz <= 3200 && msg->tone_end) {
        rx_cnt_++;
        last_rx_tone_ = msg->freq_hz;
        char lb[38];
        std::snprintf(lb, sizeof(lb), "RX TONE %luHz (%lums)",
                      static_cast<unsigned long>(msg->freq_hz),
                      static_cast<unsigned long>(msg->duration_ms));
        push_log(lb);
        log_csv("RX_TONE", lb);
        msg_ = "TONE DETECTED -> TAP ECHO+TX!";
        refresh();
    }
}

void PktRtxView::on_afsk(const AFSKDataMessage* msg) {
    if (mode_ != PktMode::AFSK || tx_live_ || !msg->is_data) return;
    rx_cnt_++;
    if ((rx_cnt_ % 4u) == 1u) {
        char lb[38];
        std::snprintf(lb, sizeof(lb), "RX AFSK BYTE 0x%02X (#%lu)",
                      static_cast<unsigned>(msg->value & 0xFFu),
                      static_cast<unsigned long>(rx_cnt_));
        push_log(lb);
        refresh();
    }
}

void PktRtxView::on_stats(const ChannelStatistics& st) {
    rssi_db_ = static_cast<int16_t>(st.max_db);
    if (mode_ == PktMode::CW && !tx_live_) refresh();
}

void PktRtxView::on_gps(const GPSPosDataMessage* msg) {
    if (msg->lat != 0.0f || msg->lon != 0.0f) {
        my_lat_ = msg->lat;
        my_lon_ = msg->lon;
        has_live_gps_ = true;
    }
}

void PktRtxView::refresh() {
    canvas.set_state(mode_, freq_hz_, tx_live_, radio::tx_armed(), rx_cnt_, tx_cnt_,
                     target_ric_, tone_a_hz_, tone_b_hz_, rssi_db_,
                     has_live_gps_ || has_home_gps_, has_live_gps_, my_lat_, my_lon_,
                     &log_, log_cnt_, msg_, err_);
}

}  // namespace ui::external_app::pkt_rtx
