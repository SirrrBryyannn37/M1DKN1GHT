/*
    Copyright (C) 2023 Bernd Herzog
    Copyright (C) 2024 Mark Thompson

    Licensed under the Apache License, Version 2.0 (the "License");
    you may not use this file except in compliance with the License.
    You may obtain a copy of the License at

        http://www.apache.org/licenses/LICENSE-2.0

    Unless required by applicable law or agreed to in writing, software
    distributed under the License is distributed on an "AS IS" BASIS,
    WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
    See the License for the specific language governing permissions and
    limitations under the License.
*/

MEMORY
{
    /*
     * External apps: regions can't overlap so addresses are corrected after build.
     * Picking uncommon address values for search & replace in binaries (no false positives) - 0xADB00000-0xADEF0000 seems to be good.
     * Also need to consider processor memory map - reading 0xADxxxxxx generates a fault which may be better than unexpected behavior.
     * External app address ranges below must match those in python file "external_app_info.py".
     */
    ram_external_app_afsk_rx            (rwx) : org = 0xADB10000, len = 32k
    ram_external_app_calculator         (rwx) : org = 0xADB20000, len = 32k
    ram_external_app_font_viewer        (rwx) : org = 0xADB30000, len = 32k
    ram_external_app_blespam            (rwx) : org = 0xADB40000, len = 32k
    ram_external_app_nrf_rx             (rwx) : org = 0xADB50000, len = 32k
    ram_external_app_coasterp           (rwx) : org = 0xADB60000, len = 32k
    ram_external_app_lge                (rwx) : org = 0xADB70000, len = 32k
    ram_external_app_lcr                (rwx) : org = 0xADB80000, len = 32k
    ram_external_app_jammer             (rwx) : org = 0xADB90000, len = 32k
    ram_external_app_gpssim             (rwx) : org = 0xADBA0000, len = 32k
    ram_external_app_spainter           (rwx) : org = 0xADBB0000, len = 32k
    ram_external_app_keyfob             (rwx) : org = 0xADBC0000, len = 32k
    ram_external_app_extsensors         (rwx) : org = 0xADBD0000, len = 32k
    ram_external_app_foxhunt_rx         (rwx) : org = 0xADBE0000, len = 32k
    ram_external_app_audio_test         (rwx) : org = 0xADBF0000, len = 32k
    ram_external_app_wardrivemap        (rwx) : org = 0xADC00000, len = 32k
    ram_external_app_tpmsrx             (rwx) : org = 0xADC10000, len = 32k
    ram_external_app_protoview          (rwx) : org = 0xADC20000, len = 32k
    ram_external_app_adsbtx             (rwx) : org = 0xADC30000, len = 32k
    ram_external_app_random_password    (rwx) : org = 0xADC40000, len = 32k
    ram_external_app_acars_rx           (rwx) : org = 0xADC50000, len = 32k
    ram_external_app_cvs_spam           (rwx) : org = 0xADC60000, len = 32k
    ram_external_app_ookbrute           (rwx) : org = 0xADC70000, len = 32k
    ram_external_app_flippertx          (rwx) : org = 0xADC80000, len = 32k
    ram_external_app_ook_editor         (rwx) : org = 0xADC90000, len = 32k
    ram_external_app_remote             (rwx) : org = 0xADCA0000, len = 32k
    ram_external_app_mcu_temperature    (rwx) : org = 0xADCB0000, len = 32k
    ram_external_app_fmradio            (rwx) : org = 0xADCC0000, len = 32k
    ram_external_app_tuner              (rwx) : org = 0xADCD0000, len = 32k
    ram_external_app_metronome          (rwx) : org = 0xADCE0000, len = 32k
    ram_external_app_app_manager        (rwx) : org = 0xADCF0000, len = 32k
    ram_external_app_hopper             (rwx) : org = 0xADD00000, len = 32k
    ram_external_app_view_wav           (rwx) : org = 0xADD10000, len = 32k
    ram_external_app_sd_wipe            (rwx) : org = 0xADD20000, len = 32k
    ram_external_app_playlist_editor    (rwx) : org = 0xADD30000, len = 32k
    ram_external_app_stopwatch          (rwx) : org = 0xADD40000, len = 32k
    ram_external_app_wefax_rx           (rwx) : org = 0xADD50000, len = 32k
    ram_external_app_debug_pmem         (rwx) : org = 0xADD60000, len = 32k
    ram_external_app_scanner            (rwx) : org = 0xADD70000, len = 32k
    ram_external_app_level              (rwx) : org = 0xADD80000, len = 32k
    ram_external_app_gfxeq              (rwx) : org = 0xADD90000, len = 32k
    ram_external_app_noaaapt_rx         (rwx) : org = 0xADDA0000, len = 32k
    ram_external_app_detector_rx        (rwx) : org = 0xADDB0000, len = 32k
    ram_external_app_ert                (rwx) : org = 0xADDC0000, len = 32k
    ram_external_app_epirb_rx           (rwx) : org = 0xADDD0000, len = 32k
    ram_external_app_soundboard         (rwx) : org = 0xADDE0000, len = 32k
    ram_external_app_bht_tx             (rwx) : org = 0xADDF0000, len = 32k
    ram_external_app_morse_practice     (rwx) : org = 0xADE00000, len = 32k
    ram_external_app_flex_rx            (rwx) : org = 0xADE10000, len = 32k
    ram_external_app_gps_live           (rwx) : org = 0xADE20000, len = 32k
    ram_external_app_subcarrx           (rwx) : org = 0xADE30000, len = 32k
    ram_external_app_siggen             (rwx) : org = 0xADE40000, len = 32k
    ram_external_app_sdusb              (rwx) : org = 0xADE50000, len = 32k
    ram_external_app_morse_radio        (rwx) : org = 0xADE60000, len = 32k
    ram_external_app_waterfall_designer (rwx) : org = 0xADE70000, len = 32k
    ram_external_app_morseradiotx       (rwx) : org = 0xADE80000, len = 32k
    ram_external_app_keeloqtx           (rwx) : org = 0xADE90000, len = 32k
    ram_external_app_rtty_rx            (rwx) : org = 0xADEA0000, len = 32k
    ram_external_app_rtty_tx            (rwx) : org = 0xADEB0000, len = 32k
    ram_external_app_tpmstx             (rwx) : org = 0xADEC0000, len = 32k
    ram_external_app_pocsag_tx          (rwx) : org = 0xADED0000, len = 32k
    ram_external_app_time_sink          (rwx) : org = 0xADEE0000, len = 32k
    ram_external_app_same_tx            (rwx) : org = 0xADEF0000, len = 32k
    ram_external_app_kiss_tnc           (rwx) : org = 0xADF00000, len = 32k
    ram_external_app_mdc_tx             (rwx) : org = 0xADF10000, len = 32k
    ram_external_app_epirb_tx           (rwx) : org = 0xADF20000, len = 32k
    ram_external_app_fpv_detect         (rwx) : org = 0xADF30000, len = 32k
    ram_external_app_p25_tx             (rwx) : org = 0xADF40000, len = 32k
    ram_external_app_two_tone_pager     (rwx) : org = 0xADF50000, len = 32k
    ram_external_app_two_tone_rx        (rwx) : org = 0xADF60000, len = 32k
    ram_external_app_flex_tx            (rwx) : org = 0xADF70000, len = 32k
    ram_external_app_hard_reset         (rwx) : org = 0xADF80000, len = 32k
    ram_external_app_secplustx          (rwx) : org = 0xADF90000, len = 32k
    ram_external_app_vor_rx             (rwx) : org = 0xADFA0000, len = 32k
    ram_external_app_vor_tx             (rwx) : org = 0xADFB0000, len = 32k
    ram_external_app_signal_hunter      (rwx) : org = 0xADFC0000, len = 32k
    ram_external_app_tetra_rx           (rwx) : org = 0xADFD0000, len = 32k
    ram_external_app_adsbrx             (rwx) : org = 0xADFE0000, len = 32k
    ram_external_app_ais_rx             (rwx) : org = 0xADFF0000, len = 32k
    ram_external_app_aprs_rx            (rwx) : org = 0xAE000000, len = 32k
    ram_external_app_aprs_tx            (rwx) : org = 0xAE010000, len = 32k
    ram_external_app_ft8_rx             (rwx) : org = 0xAE020000, len = 32k
    ram_external_app_rds_rx             (rwx) : org = 0xAE030000, len = 32k
    ram_external_app_wmbus_rx           (rwx) : org = 0xAE040000, len = 32k
    ram_external_app_spec_an            (rwx) : org = 0xAE050000, len = 32k
    ram_external_app_lcd_gamma          (rwx) : org = 0xAE060000, len = 32k
    ram_external_app_subghz_chat        (rwx) : org = 0xAE070000, len = 32k
    ram_external_app_vdl2_rx            (rwx) : org = 0xAE080000, len = 32k
    ram_external_app_horus_rx           (rwx) : org = 0xAE090000, len = 32k
    ram_external_app_wspr_rx            (rwx) : org = 0xAE0A0000, len = 32k
    ram_external_app_geo_profile        (rwx) : org = 0xAE0B0000, len = 32k
    ram_external_app_rf_radar           (rwx) : org = 0xAE0C0000, len = 32k
    ram_external_app_bug_sweep          (rwx) : org = 0xAE0D0000, len = 32k
    ram_external_app_ant_guide          (rwx) : org = 0xAE0E0000, len = 32k
    ram_external_app_ops_profile        (rwx) : org = 0xAE0F0000, len = 32k
    ram_external_app_rf_map             (rwx) : org = 0xAE100000, len = 32k
    ram_external_app_rf_calc            (rwx) : org = 0xAE110000, len = 32k
    ram_external_app_cam_vision         (rwx) : org = 0xAE120000, len = 32k
    ram_external_app_ghost_spec         (rwx) : org = 0xAE130000, len = 32k
    ram_external_app_sat_image          (rwx) : org = 0xAE140000, len = 32k
    ram_external_app_sky_radar          (rwx) : org = 0xAE150000, len = 32k
    ram_external_app_wave_lab           (rwx) : org = 0xAE160000, len = 32k
    ram_external_app_ble_radar          (rwx) : org = 0xAE170000, len = 32k
    ram_external_app_jam_scope          (rwx) : org = 0xAE180000, len = 32k
    ram_external_app_mouse_scope        (rwx) : org = 0xAE190000, len = 32k
    ram_external_app_page_feed          (rwx) : org = 0xAE1A0000, len = 32k
    ram_external_app_phantom_sky        (rwx) : org = 0xAE1B0000, len = 32k
    ram_external_app_pulse_forge        (rwx) : org = 0xAE1C0000, len = 32k
    ram_external_app_sea_radar          (rwx) : org = 0xAE1D0000, len = 32k
    ram_external_app_snap_replay        (rwx) : org = 0xAE1E0000, len = 32k
    ram_external_app_sweep_gen          (rwx) : org = 0xAE1F0000, len = 32k
    ram_external_app_tire_watch         (rwx) : org = 0xAE200000, len = 32k
    ram_external_app_touch_paint        (rwx) : org = 0xAE210000, len = 32k
    ram_external_app_sstv_cast          (rwx) : org = 0xAE220000, len = 32k
    ram_external_app_sstv_view          (rwx) : org = 0xAE230000, len = 32k
    ram_external_app_entropy_gen        (rwx) : org = 0xAE240000, len = 32k
    ram_external_app_opsec_guard        (rwx) : org = 0xAE250000, len = 32k
    ram_external_app_panic_wipe         (rwx) : org = 0xAE260000, len = 32k
    ram_external_app_rf_sentry          (rwx) : org = 0xAE270000, len = 32k
    ram_external_app_wardrive_hud       (rwx) : org = 0xAE280000, len = 32k
    ram_external_app_wifi_audit         (rwx) : org = 0xAE290000, len = 32k
    ram_external_app_emg_hub            (rwx) : org = 0xAE2A0000, len = 32k
    ram_external_app_iot_ops            (rwx) : org = 0xAE2B0000, len = 32k
    ram_external_app_same_rx            (rwx) : org = 0xAE2C0000, len = 32k
    ram_external_app_emg_comms          (rwx) : org = 0xAE2D0000, len = 32k
    ram_external_app_rfid_ops           (rwx) : org = 0xAE2E0000, len = 32k
    ram_external_app_auto_guard         (rwx) : org = 0xAE2F0000, len = 32k
    ram_external_app_drone_watch        (rwx) : org = 0xAE300000, len = 32k
    ram_external_app_threat_sweep       (rwx) : org = 0xAE310000, len = 32k
    ram_external_app_sensor_map         (rwx) : org = 0xAE320000, len = 32k
    ram_external_app_signal_id          (rwx) : org = 0xAE330000, len = 32k
    ram_external_app_voice_scan         (rwx) : org = 0xAE340000, len = 32k
    ram_external_app_auto_state         (rwx) : org = 0xAE350000, len = 32k
    ram_external_app_lab_trx            (rwx) : org = 0xAE360000, len = 32k
    ram_external_app_ble_lab            (rwx) : org = 0xAE370000, len = 32k
    ram_external_app_subghz_rtx         (rwx) : org = 0xAE380000, len = 32k
    ram_external_app_pkt_rtx            (rwx) : org = 0xAE390000, len = 32k
    ram_external_app_tx_vault           (rwx) : org = 0xAE3A0000, len = 32k
    ram_external_app_fsk_rtx            (rwx) : org = 0xAE3B0000, len = 32k
    ram_external_app_auto_snatch        (rwx) : org = 0xAE3C0000, len = 32k
    ram_external_app_rf_geiger          (rwx) : org = 0xAE3D0000, len = 32k
    ram_external_app_cell_watch         (rwx) : org = 0xAE3E0000, len = 32k
    ram_external_app_convoy_watch       (rwx) : org = 0xAE3F0000, len = 32k
    ram_external_app_rf_finger          (rwx) : org = 0xAE400000, len = 32k
    ram_external_app_smart_audit        (rwx) : org = 0xAE410000, len = 32k
    ram_external_app_spec_watch         (rwx) : org = 0xAE420000, len = 32k
    ram_external_app_tx_forge           (rwx) : org = 0xAE430000, len = 32k
}

SECTIONS
{
    .external_app_afsk_rx : ALIGN(4) SUBALIGN(4)
    {
        KEEP(*(.external_app.app_afsk_rx.application_information));
        */external/afsk_rx/*(*ui*external_app*afsk_rx*);
    } > ram_external_app_afsk_rx

    .external_app_calculator : ALIGN(4) SUBALIGN(4)
    {
        KEEP(*(.external_app.app_calculator.application_information));
        */external/calculator/*(*ui*external_app*calculator*);
    } > ram_external_app_calculator

    .external_app_font_viewer : ALIGN(4) SUBALIGN(4)
    {
        KEEP(*(.external_app.app_font_viewer.application_information));
        */external/font_viewer/*(*ui*external_app*font_viewer*);
    } > ram_external_app_font_viewer

    .external_app_blespam : ALIGN(4) SUBALIGN(4)
    {
        KEEP(*(.external_app.app_blespam.application_information));
        */external/blespam/*(*ui*external_app*blespam*);
    } > ram_external_app_blespam

    .external_app_nrf_rx : ALIGN(4) SUBALIGN(4)
    {
        KEEP(*(.external_app.app_nrf_rx.application_information));
        */external/nrf_rx/*(*ui*external_app*nrf_rx*);
    } > ram_external_app_nrf_rx

    .external_app_coasterp : ALIGN(4) SUBALIGN(4)
    {
        KEEP(*(.external_app.app_coasterp.application_information));
        */external/coasterp/*(*ui*external_app*coasterp*);
    } > ram_external_app_coasterp

    .external_app_lge : ALIGN(4) SUBALIGN(4)
    {
        KEEP(*(.external_app.app_lge.application_information));
        */external/lge/*(*ui*external_app*lge*);
    } > ram_external_app_lge

    .external_app_lcr : ALIGN(4) SUBALIGN(4)
    {
        KEEP(*(.external_app.app_lcr.application_information));
        */external/lcr/*(*ui*external_app*lcr*);
    } > ram_external_app_lcr

    .external_app_jammer : ALIGN(4) SUBALIGN(4)
    {
        KEEP(*(.external_app.app_jammer.application_information));
        */external/jammer/*(*ui*external_app*jammer*);
    } > ram_external_app_jammer

    .external_app_gpssim : ALIGN(4) SUBALIGN(4)
    {
        KEEP(*(.external_app.app_gpssim.application_information));
        */external/gpssim/*(*ui*external_app*gpssim*);
    } > ram_external_app_gpssim

    .external_app_spainter : ALIGN(4) SUBALIGN(4)
    {
        KEEP(*(.external_app.app_spainter.application_information));
        */external/spainter/*(*ui*external_app*spainter*);
    } > ram_external_app_spainter

    .external_app_keyfob : ALIGN(4) SUBALIGN(4)
    {
        KEEP(*(.external_app.app_keyfob.application_information));
        */external/keyfob/*(*ui*external_app*keyfob*);
    } > ram_external_app_keyfob

    .external_app_extsensors : ALIGN(4) SUBALIGN(4)
    {
        KEEP(*(.external_app.app_extsensors.application_information));
        */external/extsensors/*(*ui*external_app*extsensors*);
    } > ram_external_app_extsensors

    .external_app_foxhunt_rx : ALIGN(4) SUBALIGN(4)
    {
        KEEP(*(.external_app.app_foxhunt_rx.application_information));
        */external/foxhunt/*(*ui*external_app*foxhunt_rx*);
    } > ram_external_app_foxhunt_rx

    .external_app_audio_test : ALIGN(4) SUBALIGN(4)
    {
        KEEP(*(.external_app.app_audio_test.application_information));
        */external/audio_test/*(*ui*external_app*audio_test*);
    } > ram_external_app_audio_test

    .external_app_wardrivemap : ALIGN(4) SUBALIGN(4)
    {
        KEEP(*(.external_app.app_wardrivemap.application_information));
        */external/wardrivemap/*(*ui*external_app*wardrivemap*);
    } > ram_external_app_wardrivemap

    .external_app_tpmsrx : ALIGN(4) SUBALIGN(4)
    {
        KEEP(*(.external_app.app_tpmsrx.application_information));
        */external/tpmsrx/*(*ui*external_app*tpmsrx*);
    } > ram_external_app_tpmsrx

    .external_app_protoview : ALIGN(4) SUBALIGN(4)
    {
        KEEP(*(.external_app.app_protoview.application_information));
        */external/protoview/*(*ui*external_app*protoview*);
    } > ram_external_app_protoview

    .external_app_adsbtx : ALIGN(4) SUBALIGN(4)
    {
        KEEP(*(.external_app.app_adsbtx.application_information));
        */external/adsbtx/*(*ui*external_app*adsbtx*);
    } > ram_external_app_adsbtx

    .external_app_random_password : ALIGN(4) SUBALIGN(4)
    {
        KEEP(*(.external_app.app_random_password.application_information));
        */external/random_password/*(*ui*external_app*random_password*);
    } > ram_external_app_random_password

    .external_app_acars_rx : ALIGN(4) SUBALIGN(4)
    {
        KEEP(*(.external_app.app_acars_rx.application_information));
        */external/acars_rx/*(*ui*external_app*acars_rx*);
    } > ram_external_app_acars_rx

    .external_app_cvs_spam : ALIGN(4) SUBALIGN(4)
    {
        KEEP(*(.external_app.app_cvs_spam.application_information));
        */external/cvs_spam/*(*ui*external_app*cvs_spam*);
    } > ram_external_app_cvs_spam

    .external_app_ookbrute : ALIGN(4) SUBALIGN(4)
    {
        KEEP(*(.external_app.app_ookbrute.application_information));
        */external/ookbrute/*(*ui*external_app*ookbrute*);
    } > ram_external_app_ookbrute

    .external_app_flippertx : ALIGN(4) SUBALIGN(4)
    {
        KEEP(*(.external_app.app_flippertx.application_information));
        */external/flippertx/*(*ui*external_app*flippertx*);
    } > ram_external_app_flippertx

    .external_app_ook_editor : ALIGN(4) SUBALIGN(4)
    {
        KEEP(*(.external_app.app_ook_editor.application_information));
        */external/ook_editor/*(*ui*external_app*ook_editor*);
    } > ram_external_app_ook_editor

    .external_app_remote : ALIGN(4) SUBALIGN(4)
    {
        KEEP(*(.external_app.app_remote.application_information));
        */external/remote/*(*ui*external_app*remote*);
    } > ram_external_app_remote

    .external_app_mcu_temperature : ALIGN(4) SUBALIGN(4)
    {
        KEEP(*(.external_app.app_mcu_temperature.application_information));
        */external/mcu_temperature/*(*ui*external_app*mcu_temperature*);
    } > ram_external_app_mcu_temperature

    .external_app_fmradio : ALIGN(4) SUBALIGN(4)
    {
        KEEP(*(.external_app.app_fmradio.application_information));
        */external/fmradio/*(*ui*external_app*fmradio*);
    } > ram_external_app_fmradio

    .external_app_tuner : ALIGN(4) SUBALIGN(4)
    {
        KEEP(*(.external_app.app_tuner.application_information));
        */external/tuner/*(*ui*external_app*tuner*);
    } > ram_external_app_tuner

    .external_app_metronome : ALIGN(4) SUBALIGN(4)
    {
        KEEP(*(.external_app.app_metronome.application_information));
        */external/metronome/*(*ui*external_app*metronome*);
    } > ram_external_app_metronome

    .external_app_app_manager : ALIGN(4) SUBALIGN(4)
    {
        KEEP(*(.external_app.app_app_manager.application_information));
        */external/app_manager/*(*ui*external_app*app_manager*);
    } > ram_external_app_app_manager

    .external_app_hopper : ALIGN(4) SUBALIGN(4)
    {
        KEEP(*(.external_app.app_hopper.application_information));
        */external/hopper/*(*ui*external_app*hopper*);
    } > ram_external_app_hopper

    .external_app_view_wav : ALIGN(4) SUBALIGN(4)
    {
        KEEP(*(.external_app.app_view_wav.application_information));
        */external/wav_view/*(*ui*external_app*view_wav*);
    } > ram_external_app_view_wav

    .external_app_sd_wipe : ALIGN(4) SUBALIGN(4)
    {
        KEEP(*(.external_app.app_sd_wipe.application_information));
        */external/sd_wipe/*(*ui*external_app*sd_wipe*);
    } > ram_external_app_sd_wipe

    .external_app_playlist_editor : ALIGN(4) SUBALIGN(4)
    {
        KEEP(*(.external_app.app_playlist_editor.application_information));
        */external/playlist_editor/*(*ui*external_app*playlist_editor*);
    } > ram_external_app_playlist_editor

    .external_app_stopwatch : ALIGN(4) SUBALIGN(4)
    {
        KEEP(*(.external_app.app_stopwatch.application_information));
        */external/stopwatch/*(*ui*external_app*stopwatch*);
    } > ram_external_app_stopwatch

    .external_app_wefax_rx : ALIGN(4) SUBALIGN(4)
    {
        KEEP(*(.external_app.app_wefax_rx.application_information));
        */external/wefax_rx/*(*ui*external_app*wefax_rx*);
    } > ram_external_app_wefax_rx

    .external_app_debug_pmem : ALIGN(4) SUBALIGN(4)
    {
        KEEP(*(.external_app.app_debug_pmem.application_information));
        */external/debug_pmem/*(*ui*external_app*debug_pmem*);
    } > ram_external_app_debug_pmem

    .external_app_scanner : ALIGN(4) SUBALIGN(4)
    {
        KEEP(*(.external_app.app_scanner.application_information));
        */external/scanner/*(*ui*external_app*scanner*);
    } > ram_external_app_scanner

    .external_app_level : ALIGN(4) SUBALIGN(4)
    {
        KEEP(*(.external_app.app_level.application_information));
        */external/level/*(*ui*external_app*level*);
    } > ram_external_app_level

    .external_app_gfxeq : ALIGN(4) SUBALIGN(4)
    {
        KEEP(*(.external_app.app_gfxeq.application_information));
        */external/gfxeq/*(*ui*external_app*gfxeq*);
    } > ram_external_app_gfxeq

    .external_app_noaaapt_rx : ALIGN(4) SUBALIGN(4)
    {
        KEEP(*(.external_app.app_noaaapt_rx.application_information));
        */external/noaaapt_rx/*(*ui*external_app*noaaapt_rx*);
    } > ram_external_app_noaaapt_rx

    .external_app_detector_rx : ALIGN(4) SUBALIGN(4)
    {
        KEEP(*(.external_app.app_detector_rx.application_information));
        */external/detector_rx/*(*ui*external_app*detector_rx*);
    } > ram_external_app_detector_rx

    .external_app_ert : ALIGN(4) SUBALIGN(4)
    {
        KEEP(*(.external_app.app_ert.application_information));
        */external/ert/*(*ui*external_app*ert*);
    } > ram_external_app_ert

    .external_app_epirb_rx : ALIGN(4) SUBALIGN(4)
    {
        KEEP(*(.external_app.app_epirb_rx.application_information));
        */external/epirb_rx/*(*ui*external_app*epirb_rx*);
    } > ram_external_app_epirb_rx

    .external_app_soundboard : ALIGN(4) SUBALIGN(4)
    {
        KEEP(*(.external_app.app_soundboard.application_information));
        */external/soundboard/*(*ui*external_app*soundboard*);
    } > ram_external_app_soundboard

    .external_app_bht_tx : ALIGN(4) SUBALIGN(4)
    {
        KEEP(*(.external_app.app_bht_tx.application_information));
        */external/bht_tx/*(*ui*external_app*bht_tx*);
    } > ram_external_app_bht_tx

    .external_app_morse_practice : ALIGN(4) SUBALIGN(4)
    {
        KEEP(*(.external_app.app_morse_practice.application_information));
        */external/morse_practice/*(*ui*external_app*morse_practice*);
    } > ram_external_app_morse_practice

    .external_app_flex_rx : ALIGN(4) SUBALIGN(4)
    {
        KEEP(*(.external_app.app_flex_rx.application_information));
        */external/flex_rx/*(*ui*external_app*flex_rx*);
    } > ram_external_app_flex_rx

    .external_app_gps_live : ALIGN(4) SUBALIGN(4)
    {
        KEEP(*(.external_app.app_gps_live.application_information));
        */external/gps_live/*(*ui*external_app*gps_live*);
    } > ram_external_app_gps_live

    .external_app_subcarrx : ALIGN(4) SUBALIGN(4)
    {
        KEEP(*(.external_app.app_subcarrx.application_information));
        */external/subcarrx/*(*ui*external_app*subcarrx*);
    } > ram_external_app_subcarrx

    .external_app_siggen : ALIGN(4) SUBALIGN(4)
    {
        KEEP(*(.external_app.app_siggen.application_information));
        */external/siggen/*(*ui*external_app*siggen*);
    } > ram_external_app_siggen

    .external_app_sdusb : ALIGN(4) SUBALIGN(4)
    {
        KEEP(*(.external_app.app_sdusb.application_information));
        */external/sdusb/*(*ui*external_app*sdusb*);
    } > ram_external_app_sdusb

    .external_app_morse_radio : ALIGN(4) SUBALIGN(4)
    {
        KEEP(*(.external_app.app_morse_radio.application_information));
        */external/morse_radio/*(*ui*external_app*morse_radio*);
    } > ram_external_app_morse_radio

    .external_app_waterfall_designer : ALIGN(4) SUBALIGN(4)
    {
        KEEP(*(.external_app.app_waterfall_designer.application_information));
        */external/waterfall_designer/*(*ui*external_app*waterfall_designer*);
    } > ram_external_app_waterfall_designer

    .external_app_morseradiotx : ALIGN(4) SUBALIGN(4)
    {
        KEEP(*(.external_app.app_morseradiotx.application_information));
        */external/morseradiotx/*(*ui*external_app*morseradiotx*);
    } > ram_external_app_morseradiotx

    .external_app_keeloqtx : ALIGN(4) SUBALIGN(4)
    {
        KEEP(*(.external_app.app_keeloqtx.application_information));
        */external/keeloqtx/*(*ui*external_app*keeloqtx*);
    } > ram_external_app_keeloqtx

    .external_app_rtty_rx : ALIGN(4) SUBALIGN(4)
    {
        KEEP(*(.external_app.app_rtty_rx.application_information));
        */external/rtty_rx/*(*ui*external_app*rtty_rx*);
    } > ram_external_app_rtty_rx

    .external_app_rtty_tx : ALIGN(4) SUBALIGN(4)
    {
        KEEP(*(.external_app.app_rtty_tx.application_information));
        */external/rtty_tx/*(*ui*external_app*rtty_tx*);
    } > ram_external_app_rtty_tx

    .external_app_tpmstx : ALIGN(4) SUBALIGN(4)
    {
        KEEP(*(.external_app.app_tpmstx.application_information));
        */external/tpmstx/*(*ui*external_app*tpmstx*);
    } > ram_external_app_tpmstx

    .external_app_pocsag_tx : ALIGN(4) SUBALIGN(4)
    {
        KEEP(*(.external_app.app_pocsag_tx.application_information));
        */external/pocsag_tx/*(*ui*external_app*pocsag_tx*);
    } > ram_external_app_pocsag_tx

    .external_app_time_sink : ALIGN(4) SUBALIGN(4)
    {
        KEEP(*(.external_app.app_time_sink.application_information));
        */external/time_sink/*(*ui*external_app*time_sink*);
    } > ram_external_app_time_sink

    .external_app_same_tx : ALIGN(4) SUBALIGN(4)
    {
        KEEP(*(.external_app.app_same_tx.application_information));
        */external/same_tx/*(*ui*external_app*same_tx*);
    } > ram_external_app_same_tx

    .external_app_kiss_tnc : ALIGN(4) SUBALIGN(4)
    {
        KEEP(*(.external_app.app_kiss_tnc.application_information));
        */external/kiss_tnc/*(*ui*external_app*kiss_tnc*);
    } > ram_external_app_kiss_tnc

    .external_app_mdc_tx : ALIGN(4) SUBALIGN(4)
    {
        KEEP(*(.external_app.app_mdc_tx.application_information));
        */external/mdc_tx/*(*ui*external_app*mdc_tx*);
    } > ram_external_app_mdc_tx

    .external_app_epirb_tx : ALIGN(4) SUBALIGN(4)
    {
        KEEP(*(.external_app.app_epirb_tx.application_information));
        */external/epirb_tx/*(*ui*external_app*epirb_tx*);
    } > ram_external_app_epirb_tx

    .external_app_fpv_detect : ALIGN(4) SUBALIGN(4)
    {
        KEEP(*(.external_app.app_fpv_detect.application_information));
        */external/fpv_detect/*(*ui*external_app*fpv_detect*);
    } > ram_external_app_fpv_detect

    .external_app_p25_tx : ALIGN(4) SUBALIGN(4)
    {
        KEEP(*(.external_app.app_p25_tx.application_information));
        */external/p25_tx/*(*ui*external_app*p25_tx*);
    } > ram_external_app_p25_tx

    .external_app_two_tone_pager : ALIGN(4) SUBALIGN(4)
    {
        KEEP(*(.external_app.app_two_tone_pager.application_information));
        */external/two_tone_pager/*(*ui*external_app*two_tone_pager*);
    } > ram_external_app_two_tone_pager

    .external_app_two_tone_rx : ALIGN(4) SUBALIGN(4)
    {
        KEEP(*(.external_app.app_two_tone_rx.application_information));
        */external/two_tone_rx/*(*ui*external_app*two_tone_rx*);
    } > ram_external_app_two_tone_rx

    .external_app_flex_tx : ALIGN(4) SUBALIGN(4)
    {
        KEEP(*(.external_app.app_flex_tx.application_information));
        */external/flex_tx/*(*ui*external_app*flex_tx*);
    } > ram_external_app_flex_tx

    .external_app_hard_reset : ALIGN(4) SUBALIGN(4)
    {
        KEEP(*(.external_app.app_hard_reset.application_information));
        */external/hard_reset/*(*ui*external_app*hard_reset*);
    } > ram_external_app_hard_reset

    .external_app_secplustx : ALIGN(4) SUBALIGN(4)
    {
        KEEP(*(.external_app.app_secplustx.application_information));
        */external/secplustx/*(*ui*external_app*secplustx*);
    } > ram_external_app_secplustx

    .external_app_vor_rx : ALIGN(4) SUBALIGN(4)
    {
        KEEP(*(.external_app.app_vor_rx.application_information));
        */external/vor_rx/*(*ui*external_app*vor_rx*);
    } > ram_external_app_vor_rx

    .external_app_vor_tx : ALIGN(4) SUBALIGN(4)
    {
        KEEP(*(.external_app.app_vor_tx.application_information));
        */external/vor_tx/*(*ui*external_app*vor_tx*);
    } > ram_external_app_vor_tx

    .external_app_signal_hunter : ALIGN(4) SUBALIGN(4)
    {
        KEEP(*(.external_app.app_signal_hunter.application_information));
        */external/signal_hunter/*(*ui*external_app*signal_hunter*);
    } > ram_external_app_signal_hunter

    .external_app_tetra_rx : ALIGN(4) SUBALIGN(4)
    {
        KEEP(*(.external_app.app_tetra_rx.application_information));
        */external/tetra_rx/*(*ui*external_app*tetra_rx*);
    } > ram_external_app_tetra_rx

    .external_app_adsbrx : ALIGN(4) SUBALIGN(4)
    {
        KEEP(*(.external_app.app_adsbrx.application_information));
        *(*ui*external_app*adsbrx*);
    } > ram_external_app_adsbrx

    .external_app_ais_rx : ALIGN(4) SUBALIGN(4)
    {
        KEEP(*(.external_app.app_ais_rx.application_information));
        *(*ui*external_app*ais_rx*);
    } > ram_external_app_ais_rx

    .external_app_aprs_rx : ALIGN(4) SUBALIGN(4)
    {
        KEEP(*(.external_app.app_aprs_rx.application_information));
        */external/aprs_rx/*(*ui*external_app*aprs_rx*);
    } > ram_external_app_aprs_rx

    .external_app_aprs_tx : ALIGN(4) SUBALIGN(4)
    {
        KEEP(*(.external_app.app_aprs_tx.application_information));
        */external/aprs_tx/*(*ui*external_app*aprs_tx*);
    } > ram_external_app_aprs_tx

    .external_app_ft8_rx : ALIGN(4) SUBALIGN(4)
    {
        KEEP(*(.external_app.app_ft8_rx.application_information));
        */external/ft8_rx/*(*ui*external_app*ft8_rx*);
    } > ram_external_app_ft8_rx

    .external_app_rds_rx : ALIGN(4) SUBALIGN(4)
    {
        KEEP(*(.external_app.app_rds_rx.application_information));
        *(*ui*external_app*rds_rx*);
    } > ram_external_app_rds_rx

    .external_app_wmbus_rx : ALIGN(4) SUBALIGN(4)
    {
        KEEP(*(.external_app.app_wmbus_rx.application_information));
        *(*ui*external_app*wmbus_rx*);
    } > ram_external_app_wmbus_rx

    .external_app_spec_an : ALIGN(4) SUBALIGN(4)
    {
        KEEP(*(.external_app.app_spec_an.application_information));
        */external/spec_an/*(*ui*external_app*spec_an*);
    } > ram_external_app_spec_an

    .external_app_lcd_gamma : ALIGN(4) SUBALIGN(4)
    {
        KEEP(*(.external_app.app_lcd_gamma.application_information));
        */external/lcd_gamma/*(*ui*external_app*lcd_gamma*);
    } > ram_external_app_lcd_gamma

    .external_app_subghz_chat : ALIGN(4) SUBALIGN(4)
    {
        KEEP(*(.external_app.app_subghz_chat.application_information));
        */external/subghz_chat/*(*ui*external_app*subghz_chat*);
    } > ram_external_app_subghz_chat

    .external_app_vdl2_rx : ALIGN(4) SUBALIGN(4)
    {
        KEEP(*(.external_app.app_vdl2_rx.application_information));
        */external/vdl2_rx/*(*ui*external_app*vdl2_rx*);
    } > ram_external_app_vdl2_rx

    .external_app_horus_rx : ALIGN(4) SUBALIGN(4)
    {
        KEEP(*(.external_app.app_horus_rx.application_information));
        */external/horus_rx/*(*ui*external_app*horus_rx*);
    } > ram_external_app_horus_rx

    .external_app_wspr_rx : ALIGN(4) SUBALIGN(4)
    {
        KEEP(*(.external_app.app_wspr_rx.application_information));
        */external/wspr_rx/*(*ui*external_app*wspr_rx*);
    } > ram_external_app_wspr_rx

    .external_app_geo_profile : ALIGN(4) SUBALIGN(4)
    {
        KEEP(*(.external_app.app_geo_profile.application_information));
        */external/geo_profile/*(*ui*external_app*geo_profile*);
    } > ram_external_app_geo_profile

    .external_app_rf_radar : ALIGN(4) SUBALIGN(4)
    {
        KEEP(*(.external_app.app_rf_radar.application_information));
        */external/rf_radar/*(*ui*external_app*rf_radar*);
    } > ram_external_app_rf_radar

    .external_app_bug_sweep : ALIGN(4) SUBALIGN(4)
    {
        KEEP(*(.external_app.app_bug_sweep.application_information));
        */external/bug_sweep/*(*ui*external_app*bug_sweep*);
        */external/bug_sweep/*(.rodata .rodata.*);
    } > ram_external_app_bug_sweep

    .external_app_ant_guide : ALIGN(4) SUBALIGN(4)
    {
        KEEP(*(.external_app.app_ant_guide.application_information));
        */external/ant_guide/*(*ui*external_app*ant_guide*);
    } > ram_external_app_ant_guide

    .external_app_ops_profile : ALIGN(4) SUBALIGN(4)
    {
        KEEP(*(.external_app.app_ops_profile.application_information));
        */external/ops_profile/*(*ui*external_app*ops_profile*);
    } > ram_external_app_ops_profile

    .external_app_rf_map : ALIGN(4) SUBALIGN(4)
    {
        KEEP(*(.external_app.app_rf_map.application_information));
        */external/rf_map/*(*ui*external_app*rf_map*);
    } > ram_external_app_rf_map

    .external_app_rf_calc : ALIGN(4) SUBALIGN(4)
    {
        KEEP(*(.external_app.app_rf_calc.application_information));
        */external/rf_calc/*(*ui*external_app*rf_calc*);
    } > ram_external_app_rf_calc

    .external_app_cam_vision : ALIGN(4) SUBALIGN(4)
    {
        KEEP(*(.external_app.app_cam_vision.application_information));
        */external/cam_vision/*(*ui*external_app*cam_vision*);
    } > ram_external_app_cam_vision

    .external_app_ghost_spec : ALIGN(4) SUBALIGN(4)
    {
        KEEP(*(.external_app.app_ghost_spec.application_information));
        */external/ghost_spec/*(*ui*external_app*ghost_spec*);
    } > ram_external_app_ghost_spec

    .external_app_sat_image : ALIGN(4) SUBALIGN(4)
    {
        KEEP(*(.external_app.app_sat_image.application_information));
        */external/sat_image/*(*ui*external_app*sat_image*);
    } > ram_external_app_sat_image

    .external_app_sky_radar : ALIGN(4) SUBALIGN(4)
    {
        KEEP(*(.external_app.app_sky_radar.application_information));
        */external/sky_radar/*(*ui*external_app*sky_radar*);
    } > ram_external_app_sky_radar

    .external_app_wave_lab : ALIGN(4) SUBALIGN(4)
    {
        KEEP(*(.external_app.app_wave_lab.application_information));
        */external/wave_lab/*(*ui*external_app*wave_lab*);
    } > ram_external_app_wave_lab

    .external_app_ble_radar : ALIGN(4) SUBALIGN(4)
    {
        KEEP(*(.external_app.app_ble_radar.application_information));
        */external/ble_radar/*(*ui*external_app*ble_radar*);
    } > ram_external_app_ble_radar

    .external_app_jam_scope : ALIGN(4) SUBALIGN(4)
    {
        KEEP(*(.external_app.app_jam_scope.application_information));
        */external/jam_scope/*(*ui*external_app*jam_scope*);
    } > ram_external_app_jam_scope

    .external_app_mouse_scope : ALIGN(4) SUBALIGN(4)
    {
        KEEP(*(.external_app.app_mouse_scope.application_information));
        */external/mouse_scope/*(*ui*external_app*mouse_scope*);
    } > ram_external_app_mouse_scope

    .external_app_page_feed : ALIGN(4) SUBALIGN(4)
    {
        KEEP(*(.external_app.app_page_feed.application_information));
        */external/page_feed/*(*ui*external_app*page_feed*);
    } > ram_external_app_page_feed

    .external_app_phantom_sky : ALIGN(4) SUBALIGN(4)
    {
        KEEP(*(.external_app.app_phantom_sky.application_information));
        */external/phantom_sky/*(*ui*external_app*phantom_sky*);
    } > ram_external_app_phantom_sky

    .external_app_pulse_forge : ALIGN(4) SUBALIGN(4)
    {
        KEEP(*(.external_app.app_pulse_forge.application_information));
        */external/pulse_forge/*(*ui*external_app*pulse_forge*);
    } > ram_external_app_pulse_forge

    .external_app_sea_radar : ALIGN(4) SUBALIGN(4)
    {
        KEEP(*(.external_app.app_sea_radar.application_information));
        */external/sea_radar/*(*ui*external_app*sea_radar*);
    } > ram_external_app_sea_radar

    .external_app_snap_replay : ALIGN(4) SUBALIGN(4)
    {
        KEEP(*(.external_app.app_snap_replay.application_information));
        */external/snap_replay/*(*ui*external_app*snap_replay*);
    } > ram_external_app_snap_replay

    .external_app_sweep_gen : ALIGN(4) SUBALIGN(4)
    {
        KEEP(*(.external_app.app_sweep_gen.application_information));
        */external/sweep_gen/*(*ui*external_app*sweep_gen*);
    } > ram_external_app_sweep_gen

    .external_app_tire_watch : ALIGN(4) SUBALIGN(4)
    {
        KEEP(*(.external_app.app_tire_watch.application_information));
        */external/tire_watch/*(*ui*external_app*tire_watch*);
    } > ram_external_app_tire_watch

    .external_app_touch_paint : ALIGN(4) SUBALIGN(4)
    {
        KEEP(*(.external_app.app_touch_paint.application_information));
        */external/touch_paint/*(*ui*external_app*touch_paint*);
    } > ram_external_app_touch_paint

    .external_app_sstv_cast : ALIGN(4) SUBALIGN(4)
    {
        KEEP(*(.external_app.app_sstv_cast.application_information));
        */external/sstv_cast/*(*ui*external_app*sstv_cast*);
    } > ram_external_app_sstv_cast

    .external_app_sstv_view : ALIGN(4) SUBALIGN(4)
    {
        KEEP(*(.external_app.app_sstv_view.application_information));
        */external/sstv_view/*(*ui*external_app*sstv_view*);
    } > ram_external_app_sstv_view

    .external_app_entropy_gen : ALIGN(4) SUBALIGN(4)
    {
        KEEP(*(.external_app.app_entropy_gen.application_information));
        */external/entropy_gen/*(*ui*external_app*entropy_gen*);
    } > ram_external_app_entropy_gen

    .external_app_opsec_guard : ALIGN(4) SUBALIGN(4)
    {
        KEEP(*(.external_app.app_opsec_guard.application_information));
        */external/opsec_guard/*(*ui*external_app*opsec_guard*);
        */external/opsec_guard/*(.rodata .rodata.*);
    } > ram_external_app_opsec_guard

    .external_app_panic_wipe : ALIGN(4) SUBALIGN(4)
    {
        KEEP(*(.external_app.app_panic_wipe.application_information));
        */external/panic_wipe/*(*ui*external_app*panic_wipe*);
    } > ram_external_app_panic_wipe

    .external_app_rf_sentry : ALIGN(4) SUBALIGN(4)
    {
        KEEP(*(.external_app.app_rf_sentry.application_information));
        */external/rf_sentry/*(*ui*external_app*rf_sentry*);
    } > ram_external_app_rf_sentry

    .external_app_wardrive_hud : ALIGN(4) SUBALIGN(4)
    {
        KEEP(*(.external_app.app_wardrive_hud.application_information));
        */external/wardrive_hud/*(*ui*external_app*wardrive_hud*);
        */external/wardrive_hud/*(.rodata .rodata.*);
    } > ram_external_app_wardrive_hud

    .external_app_wifi_audit : ALIGN(4) SUBALIGN(4)
    {
        KEEP(*(.external_app.app_wifi_audit.application_information));
        */external/wifi_audit/*(*ui*external_app*wifi_audit*);
        */external/wifi_audit/*(.rodata .rodata.*);
    } > ram_external_app_wifi_audit

    .external_app_emg_hub : ALIGN(4) SUBALIGN(4)
    {
        KEEP(*(.external_app.app_emg_hub.application_information));
        */external/emg_hub/*(*ui*external_app*emg_hub*);
    } > ram_external_app_emg_hub

    .external_app_iot_ops : ALIGN(4) SUBALIGN(4)
    {
        KEEP(*(.external_app.app_iot_ops.application_information));
        */external/iot_ops/*(*ui*external_app*iot_ops*);
    } > ram_external_app_iot_ops

    .external_app_same_rx : ALIGN(4) SUBALIGN(4)
    {
        KEEP(*(.external_app.app_same_rx.application_information));
        */external/same_rx/*(*ui*external_app*same_rx*);
    } > ram_external_app_same_rx

    .external_app_emg_comms : ALIGN(4) SUBALIGN(4)
    {
        KEEP(*(.external_app.app_emg_comms.application_information));
        */external/emg_comms/*(*ui*external_app*emg_comms*);
    } > ram_external_app_emg_comms

    .external_app_rfid_ops : ALIGN(4) SUBALIGN(4)
    {
        KEEP(*(.external_app.app_rfid_ops.application_information));
        */external/rfid_ops/*(*ui*external_app*rfid_ops*);
        */external/rfid_ops/*(.rodata .rodata.*);
    } > ram_external_app_rfid_ops

    .external_app_auto_guard : ALIGN(4) SUBALIGN(4)
    {
        KEEP(*(.external_app.app_auto_guard.application_information));
        */external/auto_guard/*(*ui*external_app*auto_guard*);
        */external/auto_guard/*(.rodata .rodata.*);
    } > ram_external_app_auto_guard

    .external_app_drone_watch : ALIGN(4) SUBALIGN(4)
    {
        KEEP(*(.external_app.app_drone_watch.application_information));
        */external/drone_watch/*(*ui*external_app*drone_watch*);
    } > ram_external_app_drone_watch

    .external_app_threat_sweep : ALIGN(4) SUBALIGN(4)
    {
        KEEP(*(.external_app.app_threat_sweep.application_information));
        */external/threat_sweep/*(*ui*external_app*threat_sweep*);
        */external/threat_sweep/*(.rodata .rodata.*);
    } > ram_external_app_threat_sweep

    .external_app_sensor_map : ALIGN(4) SUBALIGN(4)
    {
        KEEP(*(.external_app.app_sensor_map.application_information));
        */external/sensor_map/*(*ui*external_app*sensor_map*);
        */external/sensor_map/*(.rodata .rodata.*);
    } > ram_external_app_sensor_map

    .external_app_signal_id : ALIGN(4) SUBALIGN(4)
    {
        KEEP(*(.external_app.app_signal_id.application_information));
        */external/signal_id/*(*ui*external_app*signal_id*);
    } > ram_external_app_signal_id

    .external_app_voice_scan : ALIGN(4) SUBALIGN(4)
    {
        KEEP(*(.external_app.app_voice_scan.application_information));
        */external/voice_scan/*(*ui*external_app*voice_scan*);
    } > ram_external_app_voice_scan

    .external_app_auto_state : ALIGN(4) SUBALIGN(4)
    {
        KEEP(*(.external_app.app_auto_state.application_information));
        */external/auto_state/*(*ui*external_app*auto_state*);
    } > ram_external_app_auto_state

    .external_app_lab_trx : ALIGN(4) SUBALIGN(4)
    {
        KEEP(*(.external_app.app_lab_trx.application_information));
        */external/lab_trx/*(*ui*external_app*lab_trx*);
        */external/lab_trx/*(.rodata .rodata.*);
    } > ram_external_app_lab_trx

    .external_app_ble_lab : ALIGN(4) SUBALIGN(4)
    {
        KEEP(*(.external_app.app_ble_lab.application_information));
        */external/ble_lab/*(*ui*external_app*ble_lab*);
        */external/ble_lab/*(.rodata .rodata.*);
    } > ram_external_app_ble_lab

    .external_app_subghz_rtx : ALIGN(4) SUBALIGN(4)
    {
        KEEP(*(.external_app.app_subghz_rtx.application_information));
        */external/subghz_rtx/*(*ui*external_app*subghz_rtx*);
        */external/subghz_rtx/*(.rodata .rodata.*);
    } > ram_external_app_subghz_rtx

    .external_app_pkt_rtx : ALIGN(4) SUBALIGN(4)
    {
        KEEP(*(.external_app.app_pkt_rtx.application_information));
        */external/pkt_rtx/*(*ui*external_app*pkt_rtx*);
        */external/pkt_rtx/*(.rodata .rodata.*);
    } > ram_external_app_pkt_rtx

    .external_app_tx_vault : ALIGN(4) SUBALIGN(4)
    {
        KEEP(*(.external_app.app_tx_vault.application_information));
        */external/tx_vault/*(*ui*external_app*tx_vault*);
        */external/tx_vault/*(.rodata .rodata.*);
    } > ram_external_app_tx_vault

    .external_app_fsk_rtx : ALIGN(4) SUBALIGN(4)
    {
        KEEP(*(.external_app.app_fsk_rtx.application_information));
        */external/fsk_rtx/*(*ui*external_app*fsk_rtx*);
        */external/fsk_rtx/*(.rodata .rodata.*);
    } > ram_external_app_fsk_rtx

    .external_app_auto_snatch : ALIGN(4) SUBALIGN(4)
    {
        KEEP(*(.external_app.app_auto_snatch.application_information));
        */external/auto_snatch/*(*ui*external_app*auto_snatch*);
        */external/auto_snatch/*(.rodata .rodata.*);
    } > ram_external_app_auto_snatch

    .external_app_rf_geiger : ALIGN(4) SUBALIGN(4)
    {
        KEEP(*(.external_app.app_rf_geiger.application_information));
        */external/rf_geiger/*(*ui*external_app*rf_geiger*);
        */external/rf_geiger/*(.rodata .rodata.*);
    } > ram_external_app_rf_geiger

    .external_app_cell_watch : ALIGN(4) SUBALIGN(4)
    {
        KEEP(*(.external_app.app_cell_watch.application_information));
        */external/cell_watch/*(*ui*external_app*cell_watch*);
        */external/cell_watch/*(.rodata .rodata.*);
    } > ram_external_app_cell_watch

    .external_app_convoy_watch : ALIGN(4) SUBALIGN(4)
    {
        KEEP(*(.external_app.app_convoy_watch.application_information));
        */external/convoy_watch/*(*ui*external_app*convoy_watch*);
        */external/convoy_watch/*(.rodata .rodata.*);
    } > ram_external_app_convoy_watch

    .external_app_rf_finger : ALIGN(4) SUBALIGN(4)
    {
        KEEP(*(.external_app.app_rf_finger.application_information));
        */external/rf_finger/*(*ui*external_app*rf_finger*);
        */external/rf_finger/*(.rodata .rodata.*);
    } > ram_external_app_rf_finger

    .external_app_smart_audit : ALIGN(4) SUBALIGN(4)
    {
        KEEP(*(.external_app.app_smart_audit.application_information));
        */external/smart_audit/*(*ui*external_app*smart_audit*);
        */external/smart_audit/*(.rodata .rodata.*);
    } > ram_external_app_smart_audit

    .external_app_spec_watch : ALIGN(4) SUBALIGN(4)
    {
        KEEP(*(.external_app.app_spec_watch.application_information));
        */external/spec_watch/*(*ui*external_app*spec_watch*);
        */external/spec_watch/*(.rodata .rodata.*);
    } > ram_external_app_spec_watch

    .external_app_tx_forge : ALIGN(4) SUBALIGN(4)
    {
        KEEP(*(.external_app.app_tx_forge.application_information));
        */external/tx_forge/*(*ui*external_app*tx_forge*);
        */external/tx_forge/*(.rodata .rodata.*);
    } > ram_external_app_tx_forge
}
