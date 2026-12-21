/*
 * M1DKN1GHT Sensor Map - Passive Device Identifier & Live GPS Map Tracker
 * Decodes BLE Devices/Trackers (2.4 GHz), TPMS Tire Sensors (315/433.92 MHz),
 * and APRS Radio Beacons (144.39 MHz) with Live GPS Pinning & Anti-Follow Alert.
 * 100% Passive RX Only (Zero TX, works in [SAFE] mode).
 */
#include "ui.hpp"
#include "ui_sensor_map.hpp"
#include "ui_navigation.hpp"
#include "external_app.hpp"

namespace ui::external_app::sensor_map {
void initialize_app(ui::NavigationView& nav) {
    nav.push<SensorMapView>();
}
}  // namespace ui::external_app::sensor_map

extern "C" {

__attribute__((section(".external_app.app_sensor_map.application_information"), used))
application_information_t _application_information_sensor_map = {
    /*.memory_location = */ (uint8_t*)0x00000000,
    /*.externalAppEntry = */ ui::external_app::sensor_map::initialize_app,
    /*.header_version = */ CURRENT_HEADER_VERSION,
    /*.app_version = */ VERSION_MD5,

    /*.app_name = */ "SensorMap",
    /*.bitmap_data = */ {
        0x07, 0xE0, 0x18, 0x18, 0x23, 0xC4, 0x44, 0x22,
        0x49, 0x92, 0x51, 0x8A, 0x51, 0x8A, 0x49, 0x92,
        0x44, 0x22, 0x23, 0xC4, 0x18, 0x18, 0x07, 0xE0,
        0x03, 0xC0, 0x01, 0x80, 0x01, 0x80, 0x00, 0x00
    },
    /*.icon_color = */ ui::Color(80, 224, 255).v,
    /*.menu_location = */ app_location_t::RX,
    /*.desired_menu_position = */ 1,

    /*.m4_app_tag = portapack::spi_flash::image_tag_btle_rx */ {'P', 'B', 'T', 'R'},
    /*.m4_app_offset = */ 0x00000000,
};
}
