/*
 * M1DKN1GHT Drone Watch - Real FAA Remote ID (BLE 0xFFFA) + 915M / 2.4G / 5.8G Drone Link Detector
 */
#include "ui.hpp"
#include "ui_drone_watch.hpp"
#include "ui_navigation.hpp"
#include "external_app.hpp"

namespace ui::external_app::drone_watch {
void initialize_app(ui::NavigationView& nav) {
    nav.push<DroneWatchView>();
}
}  // namespace ui::external_app::drone_watch

extern "C" {

__attribute__((section(".external_app.app_drone_watch.application_information"), used))
application_information_t _application_information_drone_watch = {
    /*.memory_location = */ (uint8_t*)0x00000000,
    /*.externalAppEntry = */ ui::external_app::drone_watch::initialize_app,
    /*.header_version = */ CURRENT_HEADER_VERSION,
    /*.app_version = */ VERSION_MD5,

    /*.app_name = */ "DroneWatch",
    /*.bitmap_data = */ {
        0x70, 0x0E, 0x88, 0x11, 0x70, 0x0E, 0x20, 0x04,
        0x17, 0xE8, 0x0F, 0xF0, 0x07, 0xE0, 0x0F, 0xF0,
        0x17, 0xE8, 0x20, 0x04, 0x70, 0x0E, 0x88, 0x11,
        0x70, 0x0E, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00
    },
    /*.icon_color = */ ui::Color(92, 212, 255).v,
    /*.menu_location = */ app_location_t::RX,
    /*.desired_menu_position = */ 2,

    /*.m4_app_tag = portapack::spi_flash::image_tag_btle_rx */ {'P', 'B', 'T', 'R'},
    /*.m4_app_offset = */ 0x00000000,
};
}
