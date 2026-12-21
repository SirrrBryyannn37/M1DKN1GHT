/*
 * M1DKN1GHT FSK/TPMS RTX - TPMS Clone/Spoof + RTTY 2-Way + Raw CC1101/RFM69 2-FSK
 */
#include "ui_fsk_rtx.hpp"

#include "baseband_api.hpp"
#include "file.hpp"
#include "portapack.hpp"
#include "portapack_shared_memory.hpp"
#include "radio.hpp"
#include "ui_font_fixed_5x8.hpp"

#include <cstdio>
#include <cstdlib>
#include <cstring>

using namespace portapack;

namespace ui::external_app::fsk_rtx {

static constexpr int64_t kBands[4] = {
    315000000LL,   // US TPMS / Sub-GHz
    433920000LL,   // EU TPMS / CC1101 / RTTY Lab
    868350000LL,   // EU ISM FSK
    915000000LL,   // US ISM CC1101 / RFM69
};

static const char* band_lbl(size_t i) {
    if (i == 0) return "315M";
    if (i == 1) return "433M";
    if (i == 2) return "868M";
    return "915M";
}

static const char* mode_lbl(FskMode m) {
    if (m == FskMode::TPMS) return "TPMS CLONE";
    if (m == FskMode::RTTY) return "RTTY 45.45";
    return "2-FSK CC1101";
}

static const char* mode_btn(FskMode m) {
    if (m == FskMode::TPMS) return "TPMS";
    if (m == FskMode::RTTY) return "RTTY";
    return "2FSK";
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

void FskRtxCanvas::paint(ui::Painter& painter) {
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

    const ui::Color hbg = tx_live_ ? ui::Color{92, 16, 16} : hdr;
    painter.fill_rectangle({r.left(), r.top(), r.width(), 22}, hbg);
    painter.draw_hline({r.left(), r.top() + 22}, r.width(), tx_live_ ? red : amber);

    char top[36];
    const int32_t mhz = static_cast<int32_t>(freq_hz_ / 1000000LL);
    const int32_t khz = static_cast<int32_t>((freq_hz_ % 1000000LL) / 1000LL);
    std::snprintf(top, sizeof(top), "%s %ld.%03ldM %s",
                  tx_live_ ? "TX!" : "RX ",
                  static_cast<long>(mhz), static_cast<long>(khz),
                  mode_lbl(mode_));
    painter.draw_string({r.left() + 6, r.top() + 7}, ui::font::fixed_5x8,
                        tx_live_ ? red : gold, hbg, top);
    painter.draw_string({r.left() + 186, r.top() + 7}, ui::font::fixed_5x8,
                        armed_ ? red : grn, hbg, armed_ ? "[ARMED]" : "[SAFE]");

    // Telemetry card (y=26..88)
    painter.fill_rectangle({r.left() + 4, r.top() + 26, 232, 62}, card);
    painter.draw_rectangle({r.left() + 4, r.top() + 26, 232, 62}, amber);

    char s1[46], s2[46], s3[48];
    std::snprintf(s1, sizeof(s1), "MODE: %-12s RX:%lu TX:%lu",
                  mode_lbl(mode_), static_cast<unsigned long>(rx_cnt_), static_cast<unsigned long>(tx_cnt_));
    if (mode_ == FskMode::TPMS) {
        std::snprintf(s2, sizeof(s2), "TX PSI: %u PSI (SCHRADER 8k192)", static_cast<unsigned>(tx_psi_));
    } else if (mode_ == FskMode::RTTY) {
        std::snprintf(s2, sizeof(s2), "TX RTTY: 45.45b 170Hz 'CQ LAB'");
    } else {
        std::snprintf(s2, sizeof(s2), "TX 2FSK: SYNC 0xD391 CC1101/LAB");
    }
    if (has_gps_) {
        char sla[14]{}, slo[14]{};
        fmt_deg(lat_, sla, sizeof(sla), 3);
        fmt_deg(lon_, slo, sizeof(slo), 3);
        std::snprintf(s3, sizeof(s3), "%s:%s,%s -> FSK_RTX_GPS",
                      live_gps_ ? "GPS" : "HOM", sla, slo);
    } else {
        std::snprintf(s3, sizeof(s3), "GPS: WAITING (UART/gotgps/HOME)");
    }
    painter.draw_string({r.left() + 10, r.top() + 33}, ui::font::fixed_5x8, gold, card, s1);
    painter.draw_string({r.left() + 10, r.top() + 49}, ui::font::fixed_5x8, cyan, card, s2);
    painter.draw_string({r.left() + 10, r.top() + 65}, ui::font::fixed_5x8, has_gps_ ? grn : dim, card, s3);

    // Body (y=94..234)
    painter.fill_rectangle({r.left() + 4, r.top() + 94, 232, 140}, ui::Color{10, 16, 30});
    painter.draw_rectangle({r.left() + 4, r.top() + 94, 232, 140}, dim);
    if (mode_ == FskMode::TPMS && tpms_ && tpms_cnt_ > 0) {
        painter.draw_string({r.left() + 10, r.top() + 99}, ui::font::fixed_5x8, gold, ui::Color{10, 16, 30},
                            "CAPTURED TPMS SENSORS (WHEEL=SEL):");
        for (size_t i = 0; i < tpms_cnt_ && i < MAX_TPMS; ++i) {
            const auto& t = (*tpms_)[i];
            const int16_t ry = static_cast<int16_t>(r.top() + 115 + i * 19);
            const bool is_sel = (i == sel_);
            const ui::Color rbg = is_sel ? ui::Color{16, 40, 90} : ui::Color{10, 16, 30};
            painter.fill_rectangle({r.left() + 8, ry, 224, 17}, rbg);
            if (is_sel) painter.draw_rectangle({r.left() + 8, ry, 224, 17}, gold);
            uint16_t psi = static_cast<uint16_t>((t.kpa * 10u) / 69u);
            char ln[44];
            std::snprintf(ln, sizeof(ln), "ID:%06lX %2uPSI %2dC x%u%c",
                          static_cast<unsigned long>(t.id & 0xFFFFFFu),
                          static_cast<unsigned>(psi), static_cast<int>(t.temp_c),
                          static_cast<unsigned>(t.hits), t.has_gps ? 'G' : ' ');
            painter.draw_string({r.left() + 12, static_cast<ui::Coord>(ry + 4)}, ui::font::fixed_5x8,
                                is_sel ? gold : ui::Color::white(), rbg, ln);
        }
    } else {
        painter.draw_string({r.left() + 10, r.top() + 104}, ui::font::fixed_5x8, gold, ui::Color{10, 16, 30},
                            "LAST RECEIVED FRAME:");
        painter.draw_string({r.left() + 10, r.top() + 126}, ui::font::fixed_5x8, grn, ui::Color{10, 16, 30},
                            last_rx_);
        painter.draw_string({r.left() + 10, r.top() + 158}, ui::font::fixed_5x8, cyan, ui::Color{10, 16, 30},
                            "TAP [TX!] TO TRANSMIT LAB FRAME");
        painter.draw_string({r.left() + 10, r.top() + 178}, ui::font::fixed_5x8, dim, ui::Color{10, 16, 30},
                            "WORKS WITH LILYGO CC1101 / SDR!");
    }

    // Status strip (y=240..258)
    const ui::Color sbg = err_ ? ui::Color{68, 16, 16} : ui::Color{18, 22, 26};
    painter.fill_rectangle({r.left() + 4, r.top() + 240, 232, 18}, sbg);
    painter.draw_string({r.left() + 8, r.top() + 245}, ui::font::fixed_5x8,
                        err_ ? red : (tx_live_ ? gold : cyan), sbg, msg_);
}

FskRtxView::FskRtxView(ui::NavigationView& nav) : nav_{nav} {
    add_children({&canvas, &btn_mode, &btn_band, &btn_tx, &btn_psi, &btn_clr});

    btn_mode.on_select = [this](ui::Button&) {
        uint8_t nm = (static_cast<uint8_t>(mode_) + 1u) % 3u;
        mode_ = static_cast<FskMode>(nm);
        btn_mode.set_text(mode_btn(mode_));
        if (mode_ != FskMode::TPMS && band_idx_ == 0) {
            band_idx_ = 1; freq_hz_ = kBands[1]; btn_band.set_text(band_lbl(1));
        }
        enter_rx();
    };
    btn_band.on_select = [this](ui::Button&) {
        band_idx_ = (band_idx_ + 1u) % 4u;
        freq_hz_ = kBands[band_idx_];
        btn_band.set_text(band_lbl(band_idx_));
        enter_rx();
    };
    btn_tx.on_select = [this](ui::Button&) {
        if (tx_live_) enter_rx();
        else start_tx();
    };
    btn_psi.on_select = [this](ui::Button&) {
        tx_psi_ = (tx_psi_ <= 12) ? 38 : static_cast<uint16_t>(tx_psi_ - 6);
        err_ = false;
        msg_ = (tx_psi_ <= 20) ? "LOW-PRESSURE ALERT PSI SET!" : "NORMAL TPMS PSI SET";
        refresh();
    };
    btn_clr.on_select = [this](ui::Button&) {
        tpms_.fill(TpmsTarget{});
        tpms_[0] = {true, 0x1A2B3Cu, 235, 24, 0, my_lat_, my_lon_, has_home_gps_};
        tpms_cnt_ = 1; sel_ = 0; rx_cnt_ = 0;
        std::snprintf(last_rx_, sizeof(last_rx_), "CLEARED - LISTENING...");
        err_ = false; msg_ = "RESET TO LAB TPMS PRESET";
        refresh();
    };

    load_home_gps();
    tpms_[0] = {true, 0x1A2B3Cu, 235, 24, 0, my_lat_, my_lon_, has_home_gps_};
    tpms_cnt_ = 1;
    enter_rx();
}

FskRtxView::~FskRtxView() { stop_radio(); }

void FskRtxView::focus() { btn_tx.focus(); }

bool FskRtxView::on_encoder(const ui::EncoderEvent delta) {
    if (mode_ == FskMode::TPMS && tpms_cnt_ > 1) {
        if (delta > 0) sel_ = (sel_ + 1) % tpms_cnt_;
        else sel_ = (sel_ == 0) ? (tpms_cnt_ - 1) : (sel_ - 1);
        refresh();
        return true;
    }
    return false;
}

void FskRtxView::load_home_gps() {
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

void FskRtxView::stop_radio() {
    if (tx_is_ook_) {
        baseband::kill_ook();
        stop_ook_file_tx();
        tx_is_ook_ = false;
    }
    tx_live_ = false;
    receiver_model.disable();
    transmitter_model.disable();
    baseband::shutdown();
}

void FskRtxView::enter_rx() {
    stop_radio();
    btn_tx.set_text("TX!");
    receiver_model.set_lna(32);
    receiver_model.set_vga(24);
    receiver_model.set_rf_amp(false);
    receiver_model.set_target_frequency(freq_hz_);

    if (mode_ == FskMode::TPMS) {
        baseband::run_image(portapack::spi_flash::image_tag_tpms);
        receiver_model.set_modulation(ReceiverModel::Mode::WidebandFMAudio);
        receiver_model.set_sampling_rate(2457600);
        receiver_model.set_baseband_bandwidth(1750000);
        receiver_model.enable();
        msg_ = "TPMS RX LIVE -> TAP [TX!] CLONE";
    } else if (mode_ == FskMode::RTTY) {
        baseband::run_image(portapack::spi_flash::image_tag_rttyrx);
        receiver_model.set_modulation(ReceiverModel::Mode::NarrowbandFMAudio);
        receiver_model.set_sampling_rate(3072000);
        receiver_model.set_baseband_bandwidth(1750000);
        baseband::set_rtty_config(4545, 170);
        receiver_model.enable();
        msg_ = "RTTY 45.45 RX -> TAP [TX!] REPLY";
    } else {
        baseband::run_image(portapack::spi_flash::image_tag_fskrx);
        receiver_model.set_modulation(ReceiverModel::Mode::NarrowbandFMAudio);
        receiver_model.set_sampling_rate(3072000);
        receiver_model.set_baseband_bandwidth(1750000);
        baseband::set_fsk(16, 0xD391u, 16, 0xAAAAu, 16, 16);
        receiver_model.enable();
        msg_ = "2-FSK RX (0xD391) -> TAP [TX!]";
    }
    err_ = false;
    refresh();
}

void FskRtxView::start_tx() {
    if (!radio::tx_armed()) {
        err_ = true; msg_ = "TX LOCKED [SAFE] - ARM IN HUB/BAR"; refresh(); return;
    }
    if (radio::tx_band_class(freq_hz_) == radio::ghost::Band::Protected) {
        err_ = true; msg_ = "BLOCKED BY BANDGUARD"; refresh(); return;
    }

    stop_radio();
    transmitter_model.set_target_frequency(freq_hz_);
    transmitter_model.set_rf_amp(false);
    transmitter_model.set_tx_gain(20);

    if (mode_ == FskMode::TPMS) {
        // Real Schrader 8.192 kbps OOK Manchester TPMS packet with valid 2-bit checksum
        const uint32_t id24 = (tpms_cnt_ > 0 && sel_ < tpms_cnt_) ? (tpms_[sel_].id & 0xFFFFFFu) : 0x1A2B3Cu;
        uint16_t kpa = static_cast<uint16_t>((tx_psi_ * 69u) / 10u);
        if (kpa > 340) kpa = 340;
        uint8_t p_raw = static_cast<uint8_t>((kpa * 3u) / 4u);
        uint64_t data = (static_cast<uint64_t>(id24) << 10) | (static_cast<uint64_t>(p_raw) << 2);
        uint32_t csum = static_cast<uint32_t>((data >> 36) & 1u);
        for (size_t i = 1; i < 37; i += 2) csum += static_cast<uint32_t>((data >> (37 - i - 2)) & 3u);
        data |= static_cast<uint64_t>((3u - (csum & 3u)) & 3u);

        baseband::run_image(portapack::spi_flash::image_tag_ook);
        ook_.frequency = freq_hz_;
        ook_.sample_rate = 2000000u;
        ook_.symbol_rate = 8192;
        ook_.repeat = 6;
        ook_.pause_symbol_duration = 16;
        ook_.payload = "1111";
        for (int i = 0; i < 14; ++i) ook_.payload += "01";
        ook_.payload += "1110";
        for (int i = 36; i >= 0; --i) ook_.payload += (((data >> i) & 1ULL) ? "10" : "01");
        tx_is_ook_ = true;
        start_ook_file_tx(ook_);
        char lb[32];
        std::snprintf(lb, sizeof(lb), "%06lX_%uPSI", static_cast<unsigned long>(id24), static_cast<unsigned>(tx_psi_));
        log_csv("TX_TPMS", lb);
        msg_ = "TX CLONED TPMS SENSOR BURST...";
    } else if (mode_ == FskMode::RTTY) {
        baseband::run_image(portapack::spi_flash::image_tag_rttytx);
        transmitter_model.set_baseband_bandwidth(2048000);
        baseband::set_sample_rate(2048000, OversampleRate::None);
        transmitter_model.set_sampling_rate(2048000);
        transmitter_model.enable();
        // Baudot ITA2 codes for "CQ LAB M1DKN1GHT"
        static constexpr uint8_t kBaudot[14] = {
            0x1F, 0x0E, 0x17, 0x04, 0x12, 0x03, 0x19, 0x04, 0x14, 0x18, 0x0A, 0x0C, 0x01, 0x10
        };
        RTTYDataMessage rm{4545, 170, -85, 85, 3, false};
        for (size_t i = 0; i < sizeof(kBaudot); ++i) rm.data[i] = kBaudot[i];
        rm.data_len = sizeof(kBaudot);
        baseband::set_rtty_config(rm);
        log_csv("TX_RTTY", "CQ_LAB_M1DKN1GHT");
        msg_ = "TX RTTY 45.45b BAUDOT...";
    } else {
        baseband::run_image(portapack::spi_flash::image_tag_fsktx);
        transmitter_model.set_sampling_rate(2280000);
        transmitter_model.set_baseband_bandwidth(1750000);
        transmitter_model.enable();
        static constexpr uint8_t kPkt[20] = {
            0xAA, 0xAA, 0xAA, 0xAA, 0xD3, 0x91, 0x0C,
            'H', 'O', 'R', 'N', 'E', 'T', '1', '-', 'L', 'A', 'B', 0x5A, 0xA5
        };
        std::memcpy(shared_memory.bb_data.data, kPkt, sizeof(kPkt));
        baseband::set_fsk_data(sizeof(kPkt) * 8u, 2280000u / 9600u, 25000u, 32u);
        log_csv("TX_2FSK", "D391_M1DKN1GHT");
        msg_ = "TX 2-FSK 9600b CC1101 PACKET...";
    }

    tx_live_ = true;
    tx_cnt_++;
    btn_tx.set_text("STOP");
    err_ = false;
    refresh();
}

void FskRtxView::on_tx_progress(bool done) {
    if (done && tx_live_) {
        enter_rx();
        msg_ = "TX COMPLETE -> RX MONITOR LIVE";
        refresh();
    }
}

void FskRtxView::on_tpms(const TPMSPacketMessage* msg) {
    if (mode_ != FskMode::TPMS || tx_live_) return;
    tpms::Packet pkt{msg->packet, msg->signal_type};
    auto reading = pkt.reading();
    if (!reading.is_valid()) return;
    rx_cnt_++;
    const auto r = reading.value();
    const uint32_t id = r.id().value();
    const uint16_t kpa = r.pressure().is_valid() ? static_cast<uint16_t>(r.pressure().value().kilopascal()) : 220u;
    const int16_t tc = r.temperature().is_valid() ? static_cast<int16_t>(r.temperature().value().celsius()) : 22;

    for (size_t i = 0; i < tpms_cnt_; ++i) {
        if (tpms_[i].id == id) {
            tpms_[i].kpa = kpa;
            tpms_[i].temp_c = tc;
            tpms_[i].hits++;
            if (has_live_gps_ || has_home_gps_) {
                tpms_[i].lat = my_lat_; tpms_[i].lon = my_lon_; tpms_[i].has_gps = true;
            }
            sel_ = i;
            refresh();
            return;
        }
    }
    const size_t slot = (tpms_cnt_ < MAX_TPMS) ? tpms_cnt_++ : (MAX_TPMS - 1);
    tpms_[slot] = {true, id, kpa, tc, 1, my_lat_, my_lon_, has_live_gps_ || has_home_gps_};
    sel_ = slot;
    char lb[32];
    std::snprintf(lb, sizeof(lb), "%06lX_%ukPa", static_cast<unsigned long>(id & 0xFFFFFFu), static_cast<unsigned>(kpa));
    log_csv("RX_TPMS", lb);
    msg_ = "TPMS CAPTURED -> TAP [TX!] CLONE!";
    refresh();
}

void FskRtxView::on_rtty(const RTTYDataMessage* msg) {
    if (mode_ != FskMode::RTTY || tx_live_) return;
    rx_cnt_++;
    std::snprintf(last_rx_, sizeof(last_rx_), "RTTY RX %u SYMBOLS (#%lu)",
                  static_cast<unsigned>(msg->data_len), static_cast<unsigned long>(rx_cnt_));
    refresh();
}

void FskRtxView::on_gps(const GPSPosDataMessage* msg) {
    if (msg->lat != 0.0f || msg->lon != 0.0f) {
        my_lat_ = msg->lat; my_lon_ = msg->lon; has_live_gps_ = true;
    }
}

void FskRtxView::log_csv(const char* kind, const char* info) {
    ensure_directory(u"LOGS");
    File f{};
    if (!f.append(u"LOGS/FSK_RTX_GPS.CSV").is_valid()) {
        char sla[16] = "0", slo[16] = "0";
        if (has_live_gps_ || has_home_gps_) {
            fmt_deg(my_lat_, sla, sizeof(sla), 5);
            fmt_deg(my_lon_, slo, sizeof(slo), 5);
        }
        char row[100];
        std::snprintf(row, sizeof(row), "%s,%ld,%s,%s,%s\r\n",
                      kind, static_cast<long>(freq_hz_), info, sla, slo);
        f.write(row, std::strlen(row));
    }
}

void FskRtxView::refresh() {
    canvas.set_state(mode_, freq_hz_, tx_live_, radio::tx_armed(), rx_cnt_, tx_cnt_,
                     &tpms_, tpms_cnt_, sel_, tx_psi_, last_rx_,
                     has_live_gps_ || has_home_gps_, has_live_gps_, my_lat_, my_lon_,
                     msg_, err_);
}

}  // namespace ui::external_app::fsk_rtx
