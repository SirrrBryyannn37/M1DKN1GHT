/*
 * Copyright (C) 2014 Jared Boone, ShareBrained Technology, Inc.
 *
 * This file is part of PortaPack.
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 2, or (at your option)
 * any later version.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program; see the file COPYING.  If not, write to
 * the Free Software Foundation, Inc., 51 Franklin Street,
 * Boston, MA 02110-1301, USA.
 */

#ifndef __RADIO_H__
#define __RADIO_H__

#include "rf_path.hpp"
#include "rx_afe_policy.hpp"

#include <cstdint>
#include <cstddef>

/* Direct access to the radio. Setting values incorrectly can damage
 * the device. Applications should use ReceiverModel or TransmitterModel
 * instead of calling these functions directly. */
namespace radio {

struct Configuration {
    rf::Frequency tuning_frequency;
    uint32_t baseband_rate;
    uint32_t baseband_filter_bandwidth;
    rf::Direction direction;
    bool rf_amp;
    int8_t lna_gain;
    int8_t vga_gain;
};

void init();

void set_direction(const rf::Direction new_direction);
bool set_tuning_frequency(const rf::Frequency frequency);
/* Skip the fixed post-retune sleep. For callers that discard samples until
 * the synthesizers settle themselves (e.g. the spectrum analyzer sweep). */
void set_fast_retune(const bool enabled);
void set_rf_amp(const bool rf_amp);
void set_lna_gain(const int_fast8_t db);
void set_vga_gain(const int_fast8_t db);
void set_tx_gain(const int_fast8_t db);
void set_baseband_filter_bandwidth_rx(const uint32_t bandwidth_minimum);
void set_baseband_filter_bandwidth_tx(const uint32_t bandwidth_minimum);
void set_baseband_rate(const uint32_t rate);
void set_antenna_bias(const bool on);

/* ARMED-GHOST-v1: fail-closed TX interlock, band-class policy, gain clamp
 * and continuous-TX watchdog. All state lives in radio.cpp, so no header
 * data members change and the external (.ppma) application ABI is intact.
 * Every rule is gated on direction == Transmit: passive RX apps and HackRF
 * USB host mode are untouched. */
namespace ghost {

enum class Block : uint8_t {
    None = 0,
    NotArmed,
    ProtectedBand,
    DutyTimeout,
};

enum class Band : uint8_t {
    Protected = 0,
    Ism,
    Unlisted,
};

}  /* namespace ghost */

/* Session arm flag (volatile: never survives a reboot). */
bool tx_armed();
/* /SETTINGS/TX_ARM.FLAG presence on the SD card. */
bool tx_flag_present();
/* True only when the session is armed and the watchdog has not tripped. */
bool tx_allowed();
/* Verdict for a TX attempt on frequency_hz (0 = whatever is tuned now). */
ghost::Block tx_block_reason(const int64_t frequency_hz);
ghost::Band tx_band_class(const int64_t frequency_hz);
void tx_arm();
void tx_disarm();
/* 1 Hz tick, driven from TransmitterModel::on_tick_second(). */
void tx_duty_tick();
uint32_t tx_duty_remaining_s();
bool tx_duty_tripped();
/* TX gain ceiling in dB for the current arm state. */
uint8_t tx_gain_clamp_db();
/* Stealth TX LED suppression (TX still runs, the lamp stays dark). */
bool tx_led_quiet();
void set_tx_led_quiet(const bool quiet);
/* GH0STD34D animated LED state & live TX indicator guard. */
bool tx_active();
bool led_anim_enabled();
void set_led_anim_enabled(const bool enabled);
bool get_mixer_invert();
bool get_baseband_invert();
void set_tx_max283x_iq_phase_calibration(const size_t v);
void set_rx_max283x_iq_phase_calibration(const size_t v);

/* Use ReceiverModel or TransmitterModel instead. */
// void enable(Configuration configuration);
// void configure(Configuration configuration);
void disable();

#ifdef PRALINE
// RX-only overrides; the one-argument APIs retain normal behavior.
bool set_tuning_frequency(rf::Frequency frequency, bool disable_afe_quarter_shift);
void set_baseband_filter_bandwidth_rx(uint32_t bandwidth_minimum, rx_afe::NarrowbandPolicy policy);
void invalidate_spi_config();
void set_rx_buff_vcm(const size_t v);
#endif

namespace debug {

namespace first_if {

uint32_t register_read(const size_t register_number);
void register_write(const size_t register_number, uint32_t value);

#ifdef PRALINE
struct TuningInfo {
    uint32_t requested_freq_mhz;
    uint32_t calculated_vco_mhz;
    uint32_t expected_n;
    uint8_t expected_lodiv;
    uint8_t expected_presc;
    bool was_called;
    uint32_t calc_lo_freq_mhz;
    uint32_t calc_vco_inside_mhz;
    uint8_t calc_lodiv_log2;
    uint8_t calc_presc_log2;
    uint64_t calc_n_q24;
};

TuningInfo get_tuning_info();
#endif

} /* namespace first_if */

namespace second_if {

uint32_t register_read(const size_t register_number);
void register_write(const size_t register_number, uint32_t value);

// TODO: This belongs somewhere else.
int8_t temp_sense();

} /* namespace second_if */

namespace rf_path_info {

rf::path::Band get_current_band();

} /* namespace rf_path_info */

#ifdef PRALINE
namespace fpga {

uint32_t register_read(const size_t register_number);
void register_write(const size_t register_number, uint32_t value);
void init();

} /* namespace fpga */

/* State tracking - GPIO pins are write-only so we cache last known state */
rf::Direction get_cached_direction();
bool get_cached_rf_amp();
int_fast8_t get_cached_lna_gain();
int_fast8_t get_cached_vga_gain();

/* FPGA RX quarter-rate shift currently programmed, in gateware encoding:
 * 0b00 none, 0b11 up, 0b01 down. */
uint8_t get_cached_quarter_shift();
#endif

namespace sgpio {

uint32_t register_read(const size_t register_number);

} /* namespace sgpio */

} /* namespace debug */

} /* namespace radio */

#endif /*__RADIO_H__*/