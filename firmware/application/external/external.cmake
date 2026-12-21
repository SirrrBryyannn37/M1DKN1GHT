set(EXTCPPSRC
	#afsk_rx   16 byte
	external/afsk_rx/main.cpp
	external/afsk_rx/ui_afsk_rx.cpp

	#calculator  632 bytes
	external/calculator/main.cpp
	external/calculator/ui_calculator.cpp

	#font_viewer 8 byte?!
	external/font_viewer/main.cpp
	external/font_viewer/ui_font_viewer.cpp

	#blespam 336 bytes - array initializers?
	external/blespam/main.cpp
	external/blespam/ui_blespam.cpp

	#analogtv 552 bytes

	#nrf_rx  40 byte
	external/nrf_rx/main.cpp
	external/nrf_rx/ui_nrf_rx.cpp

	#coasterp  0 byte
	external/coasterp/main.cpp
	external/coasterp/ui_coasterp.cpp

	#lge  120 byte
	external/lge/main.cpp
	external/lge/lge_app.cpp
	external/lge/rfm69.cpp

	#lcr - 460 byte flash
	external/lcr/main.cpp
	external/lcr/ui_lcr.cpp

	#jammer 144 byte
	external/jammer/main.cpp
	external/jammer/ui_jammer.cpp

	#gpssim  160 byte
	external/gpssim/main.cpp
	external/gpssim/gps_sim_app.cpp

	#spainter   464 byte
	external/spainter/main.cpp
	external/spainter/ui_spectrum_painter.cpp
	external/spainter/ui_spectrum_painter_text.cpp
	external/spainter/ui_spectrum_painter_image.cpp

	#keyfob 216 byte
	external/keyfob/main.cpp
	external/keyfob/ui_keyfob.cpp
	external/keyfob/ui_keyfob.hpp

	#tetris 88 byte


	#extsensors 192 byte
	external/extsensors/main.cpp
	external/extsensors/ui_extsensors.cpp
	external/extsensors/ui_extsensors.hpp

	#foxhunt 0
	external/foxhunt/main.cpp
	external/foxhunt/ui_foxhunt_rx.cpp
	external/foxhunt/ui_foxhunt_rx.hpp

	#audio_test 192 byte
	external/audio_test/main.cpp
	external/audio_test/ui_audio_test.cpp

	#wardrivemap 64 byte
	external/wardrivemap/main.cpp
	external/wardrivemap/ui_wardrivemap.cpp

	#tpmsrx 920 byte- possible shared part with baseband
	external/tpmsrx/main.cpp
	external/tpmsrx/tpms_app.cpp

	#tpmstx 800 bytes - TPMS transmit with editable fields
	external/tpmstx/main.cpp
	external/tpmstx/tpms_tx_app.cpp

	#protoview 8 byte
	external/protoview/main.cpp
	external/protoview/ui_protoview.cpp

	#adsbtx  3544 byte - adsb shared part
	external/adsbtx/main.cpp
	external/adsbtx/ui_adsb_tx.cpp

	#morse_tx 768 bytes -- disabled (legacy direct GPIO bypasses BandGuard; use morseradiotx + pkt_rtx)
	#external/morse_tx/main.cpp
	#external/morse_tx/ui_morse.cpp


	#same_tx
	external/same_tx/main.cpp
	external/same_tx/ui_same_tx.cpp

	#mdc_tx
	external/mdc_tx/main.cpp
	external/mdc_tx/ui_mdc_tx.cpp


	#random 464  bytes.
	external/random_password/main.cpp
	external/random_password/ui_random_password.cpp
	external/random_password/sha512.cpp

	#acars
	external/acars_rx/main.cpp
	external/acars_rx/acars_app.cpp

	#wefax_rx 192 bytes
	external/wefax_rx/main.cpp
	external/wefax_rx/ui_wefax_rx.cpp


	#noaaapt_rx  72 bytes
	external/noaaapt_rx/main.cpp
	external/noaaapt_rx/ui_noaaapt_rx.cpp

	#vor_rx
	external/vor_rx/main.cpp
	external/vor_rx/ui_vor_rx.cpp

	#vor_tx
	external/vor_tx/main.cpp
	external/vor_tx/ui_vor_tx.cpp

	#shoppingcart_lock 272 bytes


	#ookbrute  80 byte
	external/ookbrute/main.cpp
	external/ookbrute/ui_ookbrute.cpp

	#ook_editor  1808 bytes
	external/ook_editor/main.cpp
	external/ook_editor/ui_ook_editor.cpp

	#cvs_spam 24 byte
	external/cvs_spam/main.cpp
	external/cvs_spam/cvs_spam.cpp

	#flippertx  712 bytes
	external/flippertx/main.cpp
	external/flippertx/ui_flippertx.cpp

	#remote 1664 bytes
	external/remote/main.cpp
	external/remote/ui_remote.cpp

	#mcu_temperature    112
	external/mcu_temperature/main.cpp
	external/mcu_temperature/mcu_temperature.cpp
	external/mcu_temperature/temperature_logger.cpp

	#fmradio  640
	external/fmradio/main.cpp
	external/fmradio/ui_fmradio.cpp

	#tuner 384
	external/tuner/main.cpp
	external/tuner/ui_tuner.cpp

	#metronome 696 bytes
	external/metronome/main.cpp
	external/metronome/ui_metronome.cpp

	#app_manager 40 bytes
	external/app_manager/main.cpp
	external/app_manager/ui_app_manager.cpp

	#hopper 472 bytes
	external/hopper/main.cpp
	external/hopper/ui_hopper.cpp

	# whip calculator  48 bytes

	#geo_profile (ARMED-GHOST-v7 US State/County/Town GeoTune)
	external/geo_profile/main.cpp
	external/geo_profile/ui_geo_profile.cpp

	#rf_radar (ARMED-GHOST-v7 360-deg Directional Bearing Radar)
	external/rf_radar/main.cpp
	external/rf_radar/ui_rf_radar.cpp

	#bug_sweep (ARMED-GHOST-v7 Dedicated TSCM RF Bug Finder)
	external/bug_sweep/main.cpp
	external/bug_sweep/ui_bug_sweep.cpp

	#ant_guide (ARMED-GHOST-v7 Antenna Length & Gain Advisor)
	external/ant_guide/main.cpp
	external/ant_guide/ui_ant_guide.cpp

	#ops_profile (ARMED-GHOST-v7 1-Tap Field Deck & Quick-Launcher)
	external/ops_profile/main.cpp
	external/ops_profile/ui_ops_profile.cpp

	#rf_map (ARMED-GHOST-v7 Wave 2)
	external/rf_map/main.cpp
	external/rf_map/ui_rf_map.cpp

	#rf_calc (ARMED-GHOST-v7 Wave 2)
	external/rf_calc/main.cpp
	external/rf_calc/ui_rf_calc.cpp

	#gps_live (GH0STD34D Live Moving Own-GPS + RF APRS Target Tracker)
	external/gps_live/main.cpp
	external/gps_live/ui_gps_live.cpp

	#cam_vision (ARMED-GHOST-v8 Live Wireless Camera & FPV Video Receiver)
	external/cam_vision/main.cpp
	external/cam_vision/ui_cam_vision.cpp

	#sat_image (ARMED-GHOST-v8 Live Weather Satellite False-Color Imager)
	external/sat_image/main.cpp
	external/sat_image/ui_sat_image.cpp

	#sky_radar (ARMED-GHOST-v8 Live 2D ADS-B Aviation Radar Scope & World Map)
	external/sky_radar/main.cpp
	external/sky_radar/ui_sky_radar.cpp

	#wave_lab (ARMED-GHOST-v8 Live Sub-GHz Digital Oscilloscope & Pulse Decoder)
	external/wave_lab/main.cpp
	external/wave_lab/ui_wave_lab.cpp

	#ghost_spec (ARMED-GHOST-v8 Live 2D Color Waterfall & Multi-Mode Audio RX)
	external/ghost_spec/main.cpp
	external/ghost_spec/ui_ghost_spec.cpp

	#pulse_forge (ARMED-GHOST-v9 Interactive Sub-GHz Waveform Editor & OOK/SUB TX)
	external/pulse_forge/main.cpp
	external/pulse_forge/ui_pulse_forge.cpp

	#touch_paint (ARMED-GHOST-v9 Interactive Touchscreen RF Waterfall Art Studio)
	external/touch_paint/main.cpp
	external/touch_paint/ui_touch_paint.cpp

	#ble_radar (ARMED-GHOST-v9 2D BLE/AirTag Proximity Radar & Lab Beacon TX)
	external/ble_radar/main.cpp
	external/ble_radar/ui_ble_radar.cpp

	#sweep_gen (ARMED-GHOST-v9 Visual Signal Generator & Automated RF Sweeper)
	external/sweep_gen/main.cpp
	external/sweep_gen/ui_sweep_gen.cpp

	#snap_replay (ARMED-GHOST-v9 Unified 1-Screen IQ Capture, Waterfall & Instant Replay)
	external/snap_replay/main.cpp
	external/snap_replay/ui_snap_replay.cpp

	#jam_scope (ARMED-GHOST-v9 Visual Multi-Band RF Sweeper & Lab Noise Generator)
	external/jam_scope/main.cpp
	external/jam_scope/ui_jam_scope.cpp

	#tire_watch (ARMED-GHOST-v9 Live 2D Vehicle & TPMS Sensor Arrival Radar)
	external/tire_watch/main.cpp
	external/tire_watch/ui_tire_watch.cpp

	#sea_radar (ARMED-GHOST-v9 Live 2D Maritime AIS Ship Radar & World Map)
	external/sea_radar/main.cpp
	external/sea_radar/ui_sea_radar.cpp

	#phantom_sky (ARMED-GHOST-v9 Interactive 2D ADS-B Flight Trajectory Simulator)
	external/phantom_sky/main.cpp
	external/phantom_sky/ui_phantom_sky.cpp

	#sstv_view (ARMED-GHOST-v9 Live Full-Color SSTV Picture Receiver)
	external/sstv_view/main.cpp
	external/sstv_view/ui_sstv_view.cpp

	#sstv_cast (ARMED-GHOST-v9 Full-Color SSTV Test-Card & BMP Transmitter)
	external/sstv_cast/main.cpp
	external/sstv_cast/ui_sstv_cast.cpp

	#mouse_scope (ARMED-GHOST-v9 Live 2.4 GHz NRF24 Wireless HID & Drone Heatmap)
	external/mouse_scope/main.cpp
	external/mouse_scope/ui_mouse_scope.cpp

	#page_feed (ARMED-GHOST-v9 Live Color-Coded POCSAG Dispatch Terminal)
	external/page_feed/main.cpp
	external/page_feed/ui_page_feed.cpp

	#opsec_guard (ARMED-GHOST-v9 6-Band RF TSCM & BLE Tail-Guard Shield)
	external/opsec_guard/main.cpp
	external/opsec_guard/ui_opsec_guard.cpp

	#wardrive_hud (ARMED-GHOST-v9 Live BLE/2.4G Emitter Fingerprinting & CSV HUD)
	external/wardrive_hud/main.cpp
	external/wardrive_hud/ui_wardrive_hud.cpp

	#panic_wipe (ARMED-GHOST-v9 OPSEC Clean-Room SD Forensics Auditor & Sanitizer)
	external/panic_wipe/main.cpp
	external/panic_wipe/ui_panic_wipe.cpp

	#rf_sentry (ARMED-GHOST-v9 Unattended RF Tripwire & Burst Timeline Logger)
	external/rf_sentry/main.cpp
	external/rf_sentry/ui_rf_sentry.cpp

	#wifi_audit (ARMED-GHOST-v9 2.4/5 GHz Wi-Fi Channel & Interferer Spectrum Matrix)
	external/wifi_audit/main.cpp
	external/wifi_audit/ui_wifi_audit.cpp

	#entropy_gen (ARMED-GHOST-v9 Air-Gapped RF-Noise TRNG OPSEC Key & MAC Generator)
	external/entropy_gen/main.cpp
	external/entropy_gen/ui_entropy_gen.cpp

	#emg_hub (HORNET-1 All-50-States Emergency RF Hub)
	external/emg_hub/main.cpp
	external/emg_hub/ui_emg_hub.cpp

	#iot_ops (HORNET-1 Multi-Band IoT & Smart Device Detector + OOK Controller)
	external/iot_ops/main.cpp
	external/iot_ops/ui_iot_ops.cpp

	#same_rx (HORNET-1 All-50-States NOAA SAME / EAS Alert Monitor)
	external/same_rx/main.cpp
	external/same_rx/ui_same_rx.cpp

	#emg_comms (HORNET-1 2-Way Emergency Voice PTT & Off-Grid APRS Text)
	external/emg_comms/main.cpp
	external/emg_comms/ui_emg_comms.cpp
	external/rfid_ops/main.cpp
	external/rfid_ops/ui_rfid_ops.cpp
	external/auto_guard/main.cpp
	external/auto_guard/ui_auto_guard.cpp
	external/sensor_map/main.cpp
	external/sensor_map/ui_sensor_map.cpp
	external/signal_id/main.cpp
	external/signal_id/ui_signal_id.cpp
	external/voice_scan/main.cpp
	external/voice_scan/ui_voice_scan.cpp
	external/auto_state/main.cpp
	external/auto_state/ui_auto_state.cpp
	external/drone_watch/main.cpp
	external/drone_watch/ui_drone_watch.cpp
	external/threat_sweep/main.cpp
	external/threat_sweep/ui_threat_sweep.cpp
	external/lab_trx/main.cpp
	external/lab_trx/ui_lab_trx.cpp
	external/ble_lab/main.cpp
	external/ble_lab/ui_ble_lab.cpp
	external/subghz_rtx/main.cpp
	external/subghz_rtx/ui_subghz_rtx.cpp
	external/pkt_rtx/main.cpp
	external/pkt_rtx/ui_pkt_rtx.cpp
	external/fsk_rtx/main.cpp
	external/fsk_rtx/ui_fsk_rtx.cpp
	external/auto_snatch/main.cpp
	external/auto_snatch/ui_auto_snatch.cpp
	external/rf_geiger/main.cpp
	external/rf_geiger/ui_rf_geiger.cpp
	external/tx_vault/main.cpp
	external/tx_vault/ui_tx_vault.cpp
	external/spec_watch/main.cpp
	external/spec_watch/ui_spec_watch.cpp
	external/cell_watch/main.cpp
	external/cell_watch/ui_cell_watch.cpp
	external/rf_finger/main.cpp
	external/rf_finger/ui_rf_finger.cpp
	external/smart_audit/main.cpp
	external/smart_audit/ui_smart_audit.cpp
	external/convoy_watch/main.cpp
	external/convoy_watch/ui_convoy_watch.cpp
	external/tx_forge/main.cpp
	external/tx_forge/ui_tx_forge.cpp

	# wav viewer 1232 bytes
	external/wav_view/main.cpp
	external/wav_view/ui_view_wav.cpp


	# wipe sdcard 16 byte
	external/sd_wipe/main.cpp
	external/sd_wipe/ui_sd_wipe.cpp

	# playlist editor 232 bytes
	external/playlist_editor/main.cpp
	external/playlist_editor/ui_playlist_editor.cpp

	#snake 240 bytes


	#stopwatch 0
	external/stopwatch/main.cpp
	external/stopwatch/ui_stopwatch.cpp

	#breakout 1144 bytes

	#dinogame 0

	#doom 224

	#debug_pmem  944 byte
	external/debug_pmem/main.cpp
	external/debug_pmem/ui_debug_pmem.cpp

	#lcd_gamma
	external/lcd_gamma/main.cpp
	external/lcd_gamma/ui_lcd_gamma.cpp

	#scanner 520 byte
	external/scanner/main.cpp
	external/scanner/ui_scanner.cpp

	#level  24 byte
	external/level/main.cpp
	external/level/ui_level.cpp

	#gfxEQ 80 byte
	external/gfxeq/main.cpp
	external/gfxeq/ui_gfxeq.cpp

	#waterfall designer
	external/waterfall_designer/main.cpp
	external/waterfall_designer/ui_waterfall_designer.cpp

	#detector_rx  168 byte
	external/detector_rx/main.cpp
	external/detector_rx/ui_detector_rx.cpp

	#space_invaders  0 byte

	#blackjack 24 byte

	#battleship  256 byte

	#ert 3040 bytes - has common with baseband, could be renamed the namespace, so both could have it, but not kept in fw.
	external/ert/main.cpp
	external/ert/ert_app.cpp

	#epirb_rx 168 byte flash
	external/epirb_rx/main.cpp
	external/epirb_rx/ui_epirb_rx.cpp
	external/epirb_rx/ui_beaconlist.cpp
	external/epirb_rx/beacon_db.cpp
	external/epirb_rx/beacon.cpp
	external/epirb_rx/location.cpp

	#epirb_tx
	external/epirb_tx/main.cpp
	external/epirb_tx/ui_epirb_tx.cpp

	#soundboard  272byte  - 1236 bytes
	external/soundboard/main.cpp
	external/soundboard/soundboard_app.cpp

	#game2048   - 168 byte flash

	#bht_tx - 3920 byte flash, unknown
	external/bht_tx/main.cpp
	external/bht_tx/ui_bht_tx.cpp
	external/bht_tx/bht.cpp

	#morse_practice - 80 byte flash - bc of array initializers
	external/morse_practice/main.cpp
	external/morse_practice/ui_morse_practice.cpp

	#adult_toys_controller  144 bytes

	#flex_rx
	external/flex_rx/main.cpp
	external/flex_rx/ui_flex_rx.cpp

	#subcarrx
	external/subcarrx/main.cpp
	external/subcarrx/ui_subcar.cpp

	#siggen
	external/siggen/main.cpp
	external/siggen/ui_siggen.cpp

	#morse_radio
	external/morse_radio/main.cpp
	external/morse_radio/ui_morse_radio.cpp

	#morseradiotx
	external/morseradiotx/main.cpp
	external/morseradiotx/ui_morse_radiotx.cpp

	#keeloqtx
  	external/keeloqtx/main.cpp
  	external/keeloqtx/ui_keeloqtx.cpp

	#rtty_rx
	external/rtty_rx/main.cpp
	external/rtty_rx/ui_rtty_rx.cpp
	external/rtty_rx/baudot.cpp

	#rtty_tx
	external/rtty_tx/main.cpp
	external/rtty_tx/ui_rtty_tx.cpp
	external/rtty_tx/baudot.cpp

	#pocsag_tx
	external/pocsag_tx/main.cpp
	external/pocsag_tx/ui_pocsag_tx.cpp

	#flex_tx
	external/flex_tx/main.cpp
	external/flex_tx/ui_flex_tx.cpp

	#time_sink
	external/time_sink/main.cpp
	external/time_sink/ui_time_sink.cpp

	#kiss_tnc
	external/kiss_tnc/main.cpp
	external/kiss_tnc/ui_kiss_tnc.cpp

	#fpv_detect
	external/fpv_detect/main.cpp
	external/fpv_detect/ui_fpv_detect.cpp

	#p25_tx
	external/p25_tx/main.cpp
	external/p25_tx/ui_p25_tx.cpp

	#two_tone_pager
	external/two_tone_pager/main.cpp
	external/two_tone_pager/ui_two_tone_pager.cpp

	#two_tone_rx
	external/two_tone_rx/main.cpp
	external/two_tone_rx/ui_two_tone_rx.cpp

	#hard_reset
	external/hard_reset/main.cpp
	external/hard_reset/ui_hard_reset.cpp

	#secplustx
	external/secplustx/main.cpp
	external/secplustx/ui_secplustx.cpp
	external/secplustx/secplustx.cpp

  #signal_hunter
  external/signal_hunter/main.cpp
  external/signal_hunter/ui_signal_hunter.cpp


	#tetra rx
	external/tetra_rx/main.cpp
	external/tetra_rx/ui_tetra_rx.cpp
	external/tetra_rx/tetra_crc.cpp
	external/tetra_rx/tetra_descrambler.cpp
	external/tetra_rx/tetra_interleave.cpp
	external/tetra_rx/tetra_rcpc.cpp
	external/tetra_rx/tetra_viterbi.cpp

	#adsb rx
	external/adsbrx/main.cpp
	external/adsbrx/ui_adsb_rx.cpp

	#ais rx
	external/ais_rx/main.cpp
	external/ais_rx/ais_app.cpp

	#aprs rx
	external/aprs_rx/main.cpp
	external/aprs_rx/ui_aprs_rx.cpp

	#aprs tx
	external/aprs_tx/main.cpp
	external/aprs_tx/ui_aprs_tx.cpp

	#ft8 rx
	external/ft8_rx/main.cpp
	external/ft8_rx/ui_ft8_rx.cpp
	external/ft8_rx/ui_ft8_map.cpp

	#wspr rx
	external/wspr_rx/main.cpp
	external/wspr_rx/ui_wspr_rx.cpp

	#spectrum analyzer
	external/spec_an/main.cpp
	external/spec_an/ui_spec_an.cpp

	#sd over usb
	external/sdusb/main.cpp
	external/sdusb/ui_sd_over_usb.cpp


  	#rds_rx
    external/rds_rx/main.cpp
  	external/rds_rx/ui_rds_rx.cpp


	#wmbus
	external/wmbus_rx/main.cpp
	external/wmbus_rx/ui_wmbus_rx.cpp
	#vdl2_rx
	external/vdl2_rx/main.cpp
	external/vdl2_rx/ui_vdl2_rx.cpp
	external/vdl2_rx/vdl2_frame.cpp
	#subghz_chat
	external/subghz_chat/main.cpp
	external/subghz_chat/ui_subghz_chat.cpp
	external/subghz_chat/chat_crypto.cpp

	#horus rx
	external/horus_rx/main.cpp
	external/horus_rx/ui_horus_rx.cpp
	external/horus_rx/horus_v3.cpp
)

set(EXTAPPLIST
	afsk_rx
	calculator
	font_viewer
	blespam
	nrf_rx
	coasterp
	lge
	lcr
	jammer
	gpssim
	spainter
	keyfob
	extsensors
	foxhunt_rx
	audio_test
	wardrivemap
	tpmsrx
	tpmstx
	protoview
	adsbtx
	#morse_tx
	same_tx
	mdc_tx
	random_password
	acars_rx
	wefax_rx
	noaaapt_rx
	vor_rx
	vor_tx
	ookbrute
	ook_editor
	cvs_spam
	flippertx
	remote
	mcu_temperature
	fmradio
	tuner
	metronome
	app_manager
	hopper
	view_wav
	sd_wipe
	playlist_editor
	stopwatch
	debug_pmem
	lcd_gamma
	scanner
	level
	gfxeq
	waterfall_designer
	detector_rx
	fpv_detect
	ert
	epirb_rx
	epirb_tx
	soundboard
	bht_tx
	morse_practice
	flex_rx
	subcarrx
	siggen
	morse_radio
	morseradiotx
	keeloqtx
	rtty_rx
	rtty_tx
	pocsag_tx
	flex_tx
	time_sink
	kiss_tnc
	p25_tx
	two_tone_pager
	two_tone_rx
	hard_reset
	secplustx
    signal_hunter
    signal_hunter
	tetra_rx
	adsbrx
	ais_rx
	aprs_rx
	aprs_tx
	ft8_rx
	wspr_rx
	spec_an
	sdusb
  	rds_rx
	wmbus_rx
	vdl2_rx
	subghz_chat
	horus_rx
	geo_profile
	rf_radar
	bug_sweep
	ant_guide
	ops_profile
	rf_map
	rf_calc
	gps_live
	cam_vision
	sat_image
	sky_radar
	wave_lab
	ghost_spec
	pulse_forge
	touch_paint
	ble_radar
	sweep_gen
	snap_replay
	jam_scope
	tire_watch
	sea_radar
	phantom_sky
	sstv_view
	sstv_cast
	mouse_scope
	page_feed
	opsec_guard
	wardrive_hud
	panic_wipe
	rf_sentry
	wifi_audit
	entropy_gen
	emg_hub
	iot_ops
	same_rx
	emg_comms
	rfid_ops
	threat_sweep
	sensor_map
	voice_scan
	auto_state
	signal_id
	auto_guard
	drone_watch
	lab_trx
	ble_lab
	subghz_rtx
	pkt_rtx
	fsk_rtx
	auto_snatch
	rf_geiger
	tx_vault
	spec_watch
	cell_watch
	rf_finger
	smart_audit
	convoy_watch
	tx_forge
)


# External apps are linked into application.elf and sorted into their own regions by
# section name (see external_tier*.ld). GCC's interprocedural passes can give an app
# private clones of library functions (.constprop, .isra, .part) whose section names do
# not carry the app's namespace, so they would be linked into the main firmware instead
# of the app. Disabling these passes for the app sources keeps that code in the apps.
set_source_files_properties(
	${EXTCPPSRC}
	PROPERTIES COMPILE_OPTIONS "-fno-ipa-cp;-fno-ipa-sra;-fno-partial-inlining"
)

# Keep string literals private inside HORNET-1 RTX/Hub/GPS apps so their .rodata stays in .ppma (0 main-flash cost)
set_source_files_properties(
	external/lab_trx/ui_lab_trx.cpp
	external/ble_lab/ui_ble_lab.cpp
	external/subghz_rtx/ui_subghz_rtx.cpp
	external/pkt_rtx/ui_pkt_rtx.cpp
	external/fsk_rtx/ui_fsk_rtx.cpp
	external/auto_snatch/ui_auto_snatch.cpp
	external/rf_geiger/ui_rf_geiger.cpp
	external/tx_vault/ui_tx_vault.cpp
	external/rfid_ops/ui_rfid_ops.cpp
	external/auto_guard/ui_auto_guard.cpp
	external/opsec_guard/ui_opsec_guard.cpp
	external/threat_sweep/ui_threat_sweep.cpp
	external/bug_sweep/ui_bug_sweep.cpp
	external/wifi_audit/ui_wifi_audit.cpp
	external/wardrive_hud/ui_wardrive_hud.cpp
	external/sensor_map/ui_sensor_map.cpp
	external/spec_watch/ui_spec_watch.cpp
	external/cell_watch/ui_cell_watch.cpp
	external/rf_finger/ui_rf_finger.cpp
	external/smart_audit/ui_smart_audit.cpp
	external/convoy_watch/ui_convoy_watch.cpp
	external/tx_forge/ui_tx_forge.cpp
	PROPERTIES COMPILE_OPTIONS "-fno-ipa-cp;-fno-ipa-sra;-fno-partial-inlining;-fno-merge-constants"
)
