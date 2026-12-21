/*
 * Copyright (C) 2014 Jared Boone, ShareBrained Technology, Inc.
 * Copyright (C) 2016 Furrtek
 * Copyright (C) 2023 Kyle Reed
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

#include "transmitter_model.hpp"

#include "audio.hpp"
#include "baseband_api.hpp"
#include "event_m0.hpp"
#include "gpio.hpp"
using namespace gpio_control;

#include "portapack.hpp"
#include "portapack_persistent_memory.hpp"
#include "radio.hpp"

#include <algorithm>

using namespace hackrf::one;
using namespace portapack;

rf::Frequency TransmitterModel::target_frequency() const {
    return persistent_memory::target_frequency();
}

void TransmitterModel::set_target_frequency(rf::Frequency f) {
    persistent_memory::set_target_frequency(f);
    /* ARMED-GHOST-v1: while keyed, a protected-band change is refused so the
     * PA is never moved onto aviation / GNSS / distress spectrum. */
    if (enabled_ && radio::tx_block_reason(f) != radio::ghost::Block::None)
        return;
    update_tuning_frequency();
}

uint32_t TransmitterModel::baseband_bandwidth() const {
    return settings_.baseband_bandwidth;
}

void TransmitterModel::set_baseband_bandwidth(uint32_t v) {
    settings_.baseband_bandwidth = v;
    update_baseband_bandwidth();
}

uint32_t TransmitterModel::sampling_rate() const {
    return settings_.sampling_rate;
}

void TransmitterModel::set_sampling_rate(uint32_t v) {
    settings_.sampling_rate = v;
    update_sampling_rate();
}

uint32_t TransmitterModel::channel_bandwidth() const {
    return settings_.channel_bandwidth;
}

void TransmitterModel::set_channel_bandwidth(uint32_t v) {
    settings_.channel_bandwidth = v;
}

uint8_t TransmitterModel::tx_gain() const {
    if (persistent_memory::config_tx_disabled()) {
        return 0;
    }
    return std::min(settings_.tx_gain_db, portapack::persistent_memory::config_tx_gain_max_db());
}

void TransmitterModel::set_tx_gain(uint8_t v_db) {
    uint8_t newgain = v_db;
    if (persistent_memory::config_tx_disabled()) {
        newgain = 0;
    } else if (v_db > portapack::persistent_memory::config_tx_gain_max_db()) {
        newgain = portapack::persistent_memory::config_tx_gain_max_db();
    }
    /* ARMED-GHOST-v1: the model mirrors the hardware ceiling so the UI never
     * shows a gain the radio will not actually apply. */
    const uint8_t ghost_max = radio::tx_gain_clamp_db();
    if (newgain > ghost_max) {
        newgain = ghost_max;
    }
    settings_.tx_gain_db = newgain;
    update_tx_gain();
}

bool TransmitterModel::rf_amp() const {
    return settings_.rf_amp && !portapack::persistent_memory::config_tx_amp_disabled() && !portapack::persistent_memory::config_tx_disabled();
}

void TransmitterModel::set_rf_amp(bool enabled) {
    if (enabled && (portapack::persistent_memory::config_tx_amp_disabled() || portapack::persistent_memory::config_tx_disabled() || !radio::tx_allowed())) {
        return;
    }
    settings_.rf_amp = enabled;
    update_rf_amp();
}

void TransmitterModel::set_antenna_bias() {
    update_antenna_bias();
}

void TransmitterModel::enable() {
    /* ARMED-GHOST-v1: the UI path reports the refusal the same way the
     * existing "TX disabled" setting does, so no new dialog is needed. */
    if (radio::tx_block_reason(target_frequency()) != radio::ghost::Block::None) {
        radio::disable();

        TXDisabledMessage message;
        EventDispatcher::send_message(message);

        return;
    }

    if (portapack::persistent_memory::config_tx_disabled()) {
        radio::disable();

        TXDisabledMessage message;
        EventDispatcher::send_message(message);

        return;
    }

    enabled_ = true;
    /* ARMED-GHOST-v1: tune first. set_tuning_frequency() publishes
     * direction_frequency, and set_direction() runs the interlock verdict with
     * frequency 0 (i.e. whatever direction_frequency holds). Tuning after the
     * switch meant the verdict was judging the stale RX frequency. */
    update_tuning_frequency();
    radio::set_direction(rf::Direction::Transmit);
    update_antenna_bias();
    update_rf_amp();
    update_baseband_bandwidth();
    update_sampling_rate();
    update_tx_gain();

    signal_token_tick_second = rtc_time::signal_tick_second += [this]() {
        this->on_tick_second();
    };

    if (portapack::persistent_memory::stealth_mode()) {
        DisplaySleepMessage message;
        EventDispatcher::send_message(message);
    }
}

void TransmitterModel::disable() {
    enabled_ = false;

    radio::disable();

    rtc_time::signal_tick_second -= signal_token_tick_second;
}

void TransmitterModel::initialize() {
    settings_ = settings_t{};
}

void TransmitterModel::configure_from_app_settings(
    const app_settings::AppSettings& settings) {
    settings_.baseband_bandwidth = settings.baseband_bandwidth;
    settings_.sampling_rate = settings.sampling_rate;
    settings_.channel_bandwidth = settings.channel_bandwidth;
    settings_.tx_gain_db = settings.tx_gain;
    settings_.rf_amp = settings.tx_amp;
}

void TransmitterModel::update_tuning_frequency() {
    if (enabled_)
        radio::set_tuning_frequency(target_frequency());
}

void TransmitterModel::update_baseband_bandwidth() {
    if (enabled_)
        radio::set_baseband_filter_bandwidth_tx(baseband_bandwidth());
}

void TransmitterModel::update_sampling_rate() {
    // TODO: Move more low-level radio control stuff to M4. It'll enable tighter
    // synchronization for things like wideband (sweeping) spectrum analysis, and
    // protocols that need quick RX/TX turn-around.

    // Disabling baseband while changing sampling rates seems like a good idea...
    if (enabled_)
        radio::set_baseband_rate(sampling_rate());

    update_tuning_frequency();
}

void TransmitterModel::update_tx_gain() {
    if (enabled_)
        radio::set_tx_gain(tx_gain());
}

void TransmitterModel::update_rf_amp() {
    if (enabled_)
        radio::set_rf_amp(rf_amp());
}

void TransmitterModel::update_antenna_bias() {
    if (enabled_)
        radio::set_antenna_bias(portapack::get_antenna_bias());
}

void TransmitterModel::on_tick_second() {
    /* ARMED-GHOST-v1: continuous-TX watchdog. Reuses the 1 Hz tick this
     * model already subscribes to, so no extra thread is created. */
    radio::tx_duty_tick();

    if (portapack::persistent_memory::stealth_mode() && !radio::tx_led_quiet())
        led_tx.toggle();
}
