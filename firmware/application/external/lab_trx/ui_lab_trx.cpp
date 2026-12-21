/*
 * M1DKN1GHT Lab TRX - All-in-One ISM Bench RX/TX Loopback & Antenna/Link Tester
 * Compact external .ppma implementation (0 bytes main flash ROM leak).
 */
#include "ui_lab_trx.hpp"

#include "audio.hpp"
#include "baseband_api.hpp"
#include "portapack.hpp"
#include "radio.hpp"
#include "ui_font_fixed_5x8.hpp"
#include "ui_font_fixed_8x16.hpp"

#include <algorithm>
#include <cstdio>

using namespace portapack;

namespace ui::external_app::lab_trx {

static constexpr LabPreset kPresets[6] = {
    {315000000LL,  "315.00M ISM", "Keyfob / TPMS / LilyGO"},
    {433920000LL,  "433.92M ISM", "Smart Plugs / LilyGO CC1101"},
    {915000000LL,  "915.00M ISM", "LoRa / Meshtastic / 4dBi"},
    {2440000000LL, "2440.0M ISM", "2.4G BLE / Wi-Fi / LPDA"},
    {146520000LL,  "146.52M 2m ", "VHF Simplex Bench Test"},
    {446000000LL,  "446.00M 70c", "UHF Simplex Bench Test"},
};

const char* tx_mode_label(TxMode m) {
    if (m == TxMode::CW) return "CW CARRIER (ANT/TINYSA)";
    if (m == TxMode::FM_1K) return "FM 1kHz TONE (RX TEST)";
    if (m == TxMode::AM_1K) return "AM 1kHz TONE (SCOPE)";
    return "OOK 0xA55A3C (LILYGO)";
}

const char* tx_mode_btn(TxMode m) {
    if (m == TxMode::CW) return "M:CW";
    if (m == TxMode::FM_1K) return "M:FM1K";
    if (m == TxMode::AM_1K) return "M:AM1K";
    return "M:OOK";
}

const char* tx_block_msg(radio::ghost::Block blk) {
    if (blk == radio::ghost::Block::ProtectedBand) return "BLOCKED: PROTECTED BAND";
    if (blk == radio::ghost::Block::DutyTimeout) return "BLOCKED: 60s DUTY LIMIT";
    return "LOCKED: [SAFE] ARM ON HOME";
}

/* LabTrxHudCanvas *******************************************************/

void LabTrxHudCanvas::paint(ui::Painter& painter) {
    const auto r = screen_rect();
    const ui::Color bg{6, 9, 16};
    const ui::Color gold{92, 212, 255};
    const ui::Color amber{28, 136, 255};
    const ui::Color red{255, 58, 68};
    const ui::Color grn{0, 232, 136};
    const ui::Color cyan{80, 224, 255};
    const ui::Color card{10, 16, 30};

    painter.fill_rectangle(r, bg);
    painter.draw_rectangle(r, tx_live_ ? red : amber);

    // Top 3D status banner
    const ui::Color hdr_bg = tx_live_ ? ui::Color{92, 18, 14}
                                      : (armed_ ? ui::Color{14, 34, 74} : ui::Color{10, 24, 54});
    painter.fill_rectangle({r.left() + 1, r.top() + 1, r.width() - 2, 20}, hdr_bg);
    painter.draw_hline({r.left() + 1, r.top() + 1}, r.width() - 2, tx_live_ ? red : gold);
    const char* hdr_txt = tx_live_
                              ? "NL BENCH // TRANSMITTING LIVE!"
                              : (armed_ ? "NL BENCH // [ARMED] RX READY" : "NL BENCH // [SAFE] RX ONLY");
    painter.draw_string({r.left() + 8, r.top() + 6}, ui::font::fixed_5x8,
                        tx_live_ ? red : (armed_ ? gold : grn), hdr_bg, hdr_txt);

    // Main Frequency & Preset Card (y=26..96)
    painter.fill_rectangle({r.left() + 8, r.top() + 26, r.width() - 16, 68}, card);
    painter.draw_rectangle({r.left() + 8, r.top() + 26, r.width() - 16, 68}, tx_live_ ? red : cyan);
    painter.draw_hline({r.left() + 9, r.top() + 27}, r.width() - 18, tx_live_ ? red : gold);

    const uint32_t mhz = static_cast<uint32_t>(freq_hz_ / 1000000LL);
    const uint32_t khz = static_cast<uint32_t>((freq_hz_ % 1000000LL) / 1000LL);
    char fbuf[26];
    std::snprintf(fbuf, sizeof(fbuf), "%lu.%03lu MHz",
                  static_cast<unsigned long>(mhz), static_cast<unsigned long>(khz));
    painter.draw_string({r.left() + 16, r.top() + 33}, ui::font::fixed_8x16,
                        tx_live_ ? red : gold, card, fbuf);

    char bbuf[36];
    std::snprintf(bbuf, sizeof(bbuf), "%-11s | TX:%s",
                  band_name_, tx_live_ ? "ON " : "OFF");
    painter.draw_string({r.left() + 16, r.top() + 55}, ui::font::fixed_5x8, cyan, card, bbuf);
    painter.draw_string({r.left() + 16, r.top() + 68}, ui::font::fixed_5x8, ui::Color::white(), card, band_desc_);

    char tbuf[36];
    std::snprintf(tbuf, sizeof(tbuf), "MODE: %s", tx_mode_label(tx_mode_));
    painter.draw_string({r.left() + 16, r.top() + 81}, ui::font::fixed_5x8, amber, card, tbuf);

    // Live RSSI / Signal Strength Meter + Peak Hold (y=102..148)
    char rbuf[40];
    if (tx_live_) {
        std::snprintf(rbuf, sizeof(rbuf), "TX GAIN:%udB  BURSTS:%lu",
                      static_cast<unsigned>(gain_db_), static_cast<unsigned long>(tx_bursts_));
    } else {
        std::snprintf(rbuf, sizeof(rbuf), "RX:%ddB PK:%ddB %s",
                      static_cast<int>(cur_db_), static_cast<int>(peak_db_),
                      audio_on_ ? "AUD:ON" : "MUTE");
    }
    painter.draw_string({r.left() + 8, r.top() + 102}, ui::font::fixed_5x8,
                        tx_live_ ? red : gold, bg, rbuf);

    // 28-segment 3D LED Bar with Peak Hold marker
    const int16_t bx = static_cast<int16_t>(r.left() + 8);
    constexpr int16_t segs = 28;
    const uint8_t disp_pct = tx_live_ ? static_cast<uint8_t>(68 + ((anim_ * 7) & 31)) : sig_pct_;
    const int16_t lit = static_cast<int16_t>((disp_pct * segs + 50) / 100);
    for (int16_t s = 0; s < segs; ++s) {
        const int16_t sx = static_cast<int16_t>(bx + s * 8);
        if (s < lit) {
            ui::Color c = tx_live_ ? red : ((s > 21) ? red : ((s > 13) ? amber : grn));
            painter.fill_rectangle({sx, static_cast<ui::Coord>(r.top() + 115), 6, 18}, c);
            painter.fill_rectangle({sx, static_cast<ui::Coord>(r.top() + 115), 6, 2}, ui::Color{180, 236, 255});
        } else {
            painter.fill_rectangle({sx, static_cast<ui::Coord>(r.top() + 115), 6, 18}, ui::Color{24, 24, 30});
        }
    }
    if (!tx_live_ && peak_pct_ > 2) {
        const int16_t pkx = static_cast<int16_t>(bx + (peak_pct_ * 222) / 100);
        painter.fill_rectangle({pkx, static_cast<ui::Coord>(r.top() + 112), 2, 24}, cyan);
    }

    // 18-Bar Animated RF Waveform / Carrier Visualizer (y=142..196)
    painter.fill_rectangle({r.left() + 8, r.top() + 142, 224, 52}, ui::Color{14, 15, 18});
    painter.draw_rectangle({r.left() + 8, r.top() + 142, 224, 52}, tx_live_ ? red : ui::Color{20, 52, 116});
    static constexpr uint8_t kWave[16] = {5, 9, 13, 16, 14, 10, 6, 8, 12, 16, 15, 11, 7, 5, 9, 13};
    for (int16_t b = 0; b < 18; ++b) {
        uint8_t wv = kWave[(b + anim_) & 15];
        int16_t h = 4;
        if (tx_live_) {
            if (tx_mode_ == TxMode::CW) h = 38;
            else if (tx_mode_ == TxMode::OOK_PING) h = (((b + anim_) & 3) < 2) ? 40 : 4;
            else h = static_cast<int16_t>(14 + wv * 2);
        } else {
            h = static_cast<int16_t>(4 + (wv * sig_pct_) / 42);
        }
        if (h > 42) h = 42;
        const int16_t ex = static_cast<int16_t>(r.left() + 14 + b * 12);
        const int16_t ey = static_cast<int16_t>(r.top() + 190 - h);
        ui::Color ec = tx_live_ ? red : ((h > 26) ? gold : grn);
        painter.fill_rectangle({ex, ey, 8, h}, ec);
        painter.fill_rectangle({ex, ey, 8, 2}, tx_live_ ? gold : ui::Color::white());
    }

    // Status Strip & Quick Lab Instructions (y=202..250)
    const ui::Color sbg = status_err_ ? ui::Color{70, 16, 16} : ui::Color{20, 22, 28};
    painter.fill_rectangle({r.left() + 8, r.top() + 202, 224, 18}, sbg);
    painter.draw_rectangle({r.left() + 8, r.top() + 202, 224, 18}, status_err_ ? red : amber);
    painter.draw_string({r.left() + 12, r.top() + 207}, ui::font::fixed_5x8,
                        status_err_ ? red : (tx_live_ ? gold : cyan), sbg, status_msg_);

    painter.draw_string({r.left() + 8, r.top() + 226}, ui::font::fixed_5x8, gold, bg,
                        "BAND=ISM Preset | MODE=CW/FM/AM/OOK");
    painter.draw_string({r.left() + 8, r.top() + 239}, ui::font::fixed_5x8, ui::Color::light_grey(), bg,
                        "WHEEL=+/-25kHz  | Use 50ohm/Lab Only");
}

/* LabTrxView ************************************************************/

LabTrxView::LabTrxView(ui::NavigationView& nav) : nav_{nav} {
    add_children({&hud, &btn_band, &btn_mode, &btn_tx, &btn_aud, &btn_clr});

    btn_band.on_select = [this](ui::Button&) {
        if (tx_live_) stop_tx_return_rx("TX STOPPED FOR BAND SWITCH", false);
        select_preset((preset_idx_ + 1u) % kNumPresets);
    };
    btn_mode.on_select = [this](ui::Button&) { cycle_tx_mode(); };
    btn_tx.on_select = [this](ui::Button&) {
        if (tx_live_) stop_tx_return_rx("TX STOPPED -> RX LIVE", false);
        else start_tx();
    };
    btn_aud.on_select = [this](ui::Button&) { toggle_audio(); };
    btn_clr.on_select = [this](ui::Button&) {
        peak_db_ = cur_db_;
        peak_pct_ = sig_pct_;
        status_err_ = false;
        status_msg_ = "PEAK HOLD RESET";
        refresh_hud();
    };

    audio::set_rate(audio::Rate::Hz_24000);
    audio::output::start();
    audio::output::mute();
    select_preset(1);
}

LabTrxView::~LabTrxView() {
    audio::output::stop();
    stop_all_radio();
}

void LabTrxView::focus() { btn_tx.focus(); }

bool LabTrxView::on_encoder(const ui::EncoderEvent delta) {
    if (tx_live_) return true;
    freq_hz_ += (delta > 0 ? 25000LL : -25000LL);
    if (freq_hz_ < 10000000LL) freq_hz_ = 10000000LL;
    if (freq_hz_ > 6000000000LL) freq_hz_ = 6000000000LL;
    receiver_model.set_target_frequency(freq_hz_);
    peak_db_ = -95;
    peak_pct_ = 0;
    refresh_hud();
    return true;
}

void LabTrxView::stop_all_radio() {
    if (tx_is_ook_) {
        baseband::kill_ook();
        stop_ook_file_tx();
        tx_is_ook_ = false;
    }
    if (tx_live_) {
        baseband::set_siggen_config(0, 0, 0);
        tx_live_ = false;
    }
    receiver_model.disable();
    transmitter_model.disable();
    baseband::shutdown();
}

void LabTrxView::enter_rx_mode() {
    stop_all_radio();
    btn_tx.set_text("TX!");
    baseband::run_image(portapack::spi_flash::image_tag_nfm_audio);
    receiver_model.set_modulation(ReceiverModel::Mode::NarrowbandFMAudio);
    receiver_model.set_hidden_offset(0);
    receiver_model.set_sampling_rate(3072000);
    receiver_model.set_baseband_bandwidth(1750000);
    receiver_model.set_lna(32);
    receiver_model.set_vga(28);
    receiver_model.set_rf_amp(false);
    receiver_model.set_nbfm_configuration(0);
    receiver_model.set_squelch_level(0);
    receiver_model.set_target_frequency(freq_hz_);
    receiver_model.enable();
    baseband::set_audio_ddc_frequency(0);
    if (audio_on_) audio::output::unmute();
    else audio::output::mute();
    refresh_hud();
}

void LabTrxView::select_preset(size_t idx) {
    preset_idx_ = idx % kNumPresets;
    freq_hz_ = kPresets[preset_idx_].freq_hz;
    cur_db_ = -95;
    peak_db_ = -95;
    sig_pct_ = 0;
    peak_pct_ = 0;
    status_err_ = false;
    status_msg_ = "RX MONITOR LIVE (WHEEL=TUNE)";
    enter_rx_mode();
}

void LabTrxView::cycle_tx_mode() {
    if (tx_live_) stop_tx_return_rx("TX STOPPED FOR MODE SWITCH", false);
    tx_mode_ = static_cast<TxMode>((static_cast<uint8_t>(tx_mode_) + 1u) % 4u);
    btn_mode.set_text(tx_mode_btn(tx_mode_));
    status_err_ = false;
    status_msg_ = tx_mode_label(tx_mode_);
    refresh_hud();
}

void LabTrxView::toggle_audio() {
    audio_on_ = !audio_on_;
    btn_aud.set_text(audio_on_ ? "AUD" : "MUTE");
    if (!tx_live_) {
        if (audio_on_) audio::output::unmute();
        else audio::output::mute();
    }
    refresh_hud();
}

void LabTrxView::start_tx() {
    const auto blk = radio::tx_block_reason(freq_hz_);
    if (blk != radio::ghost::Block::None) {
        status_err_ = true;
        status_msg_ = tx_block_msg(blk);
        refresh_hud();
        return;
    }

    audio::output::mute();
    stop_all_radio();
    gain_db_ = std::min<uint8_t>(14, radio::tx_gain_clamp_db());

    if (tx_mode_ == TxMode::OOK_PING) {
        baseband::run_image(portapack::spi_flash::image_tag_ook);
        ook_data_.frequency = freq_hz_;
        ook_data_.sample_rate = 2280000U;
        ook_data_.symbol_rate = 2857;
        ook_data_.repeat = 6;
        ook_data_.pause_symbol_duration = 32;
        ook_data_.payload.clear();
        ook_data_.payload.reserve(96);
        constexpr uint32_t kPingWord = 0xA55A3Cu;
        for (int bit = 23; bit >= 0; --bit) {
            const bool one = ((kPingWord >> bit) & 1u) != 0;
            ook_data_.payload.push_back('1');
            ook_data_.payload.push_back(one ? '1' : '0');
            ook_data_.payload.push_back(one ? '1' : '0');
            ook_data_.payload.push_back('0');
        }
        tx_live_ = true;
        tx_is_ook_ = true;
        start_ook_file_tx(ook_data_);
        if (!radio::tx_active()) {
            const auto post = radio::tx_block_reason(freq_hz_);
            stop_tx_return_rx(post != radio::ghost::Block::None ? tx_block_msg(post) : "LOCKED: [SAFE]", true);
            return;
        }
        tx_bursts_++;
        btn_tx.set_text("STOP");
        status_err_ = false;
        status_msg_ = "TX OOK PING 0xA55A3C...";
        refresh_hud();
        return;
    }

    // CW / FM 1kHz / AM 1kHz via siggen baseband
    baseband::run_image(portapack::spi_flash::image_tag_siggen);
    transmitter_model.set_target_frequency(freq_hz_);
    transmitter_model.set_sampling_rate(1536000);
    transmitter_model.set_baseband_bandwidth(1750000);
    transmitter_model.set_channel_bandwidth(10000);
    transmitter_model.set_tx_gain(gain_db_);
    transmitter_model.set_rf_amp(false);
    transmitter_model.enable();

    if (!radio::tx_active()) {
        const auto post = radio::tx_block_reason(freq_hz_);
        stop_tx_return_rx(post != radio::ghost::Block::None ? tx_block_msg(post) : "LOCKED: [SAFE]", true);
        return;
    }

    uint32_t mod = 0;  // 0=CW, 1=FM, 5=AM
    if (tx_mode_ == TxMode::FM_1K) mod = 1;
    else if (tx_mode_ == TxMode::AM_1K) mod = 5;

    baseband::set_siggen_tone(1000);
    baseband::set_siggen_config(10000, (mod << 4), 0);

    tx_live_ = true;
    tx_is_ook_ = false;
    tx_bursts_++;
    btn_tx.set_text("STOP");
    status_err_ = false;
    status_msg_ = (tx_mode_ == TxMode::CW) ? "TX CW CARRIER LIVE"
                                           : (tx_mode_ == TxMode::FM_1K ? "TX FM 1kHz TONE LIVE" : "TX AM 1kHz TONE LIVE");
    refresh_hud();
}

void LabTrxView::stop_tx_return_rx(const char* msg, bool err) {
    status_msg_ = msg;
    status_err_ = err;
    enter_rx_mode();
}

void LabTrxView::on_stats(const ChannelStatistics& st) {
    cur_db_ = static_cast<int16_t>(st.max_db);
    if (cur_db_ > peak_db_) peak_db_ = cur_db_;
    int32_t pct = (cur_db_ + 100) * 100 / 80;
    if (pct < 2) pct = 2;
    if (pct > 99) pct = 99;
    sig_pct_ = static_cast<uint8_t>(pct);
    if (sig_pct_ > peak_pct_) peak_pct_ = sig_pct_;
}

void LabTrxView::on_frame_sync() {
    if (++frame_div_ < 6) return;
    frame_div_ = 0;
    anim_++;
    if (tx_live_ && !radio::tx_active()) {
        const auto blk = radio::tx_block_reason(freq_hz_);
        stop_tx_return_rx(blk != radio::ghost::Block::None ? tx_block_msg(blk) : "TX AUTO-STOPPED ([SAFE])", true);
        return;
    }
    refresh_hud();
}

void LabTrxView::refresh_hud() {
    const bool armed = (radio::tx_block_reason(freq_hz_) == radio::ghost::Block::None);
    hud.set_state(freq_hz_, kPresets[preset_idx_].short_name, kPresets[preset_idx_].desc,
                  tx_mode_, tx_live_, armed, audio_on_,
                  cur_db_, peak_db_, sig_pct_, peak_pct_,
                  gain_db_, tx_bursts_, anim_, status_msg_, status_err_);
}

}  // namespace ui::external_app::lab_trx
