/*
 * ARMED-GHOST-v9 SeaRadar - Live 2D Maritime AIS Ship Radar & World Map
 */

#include "ui.hpp"
#include "ui_sea_radar.hpp"
#include "ui_navigation.hpp"
#include "external_app.hpp"

namespace ui::external_app::sea_radar {
void initialize_app(ui::NavigationView& nav) {
    nav.push<SeaRadarView>();
}
}  // namespace ui::external_app::sea_radar

extern "C" {

__attribute__((section(".external_app.app_sea_radar.application_information"), used))
application_information_t _application_information_sea_radar = {
    /*.memory_location = */ (uint8_t*)0x00000000,
    /*.externalAppEntry = */ ui::external_app::sea_radar::initialize_app,
    /*.header_version = */ CURRENT_HEADER_VERSION,
    /*.app_version = */ VERSION_MD5,

    /*.app_name = */ "SeaRadar",
    /*.bitmap_data = */ {
        0x01, 0x80, 0x01, 0x80, 0x07, 0xE0, 0x01, 0x80,
        0x01, 0x80, 0x01, 0x80, 0x31, 0x8C, 0x21, 0x84,
        0x41, 0x82, 0x41, 0x82, 0x61, 0x86, 0x3F, 0xFC,
        0x1F, 0xF8, 0x07, 0xE0, 0x01, 0x80, 0x00, 0x00
    },
    /*.icon_color = */ ui::Color::blue().v,
    /*.menu_location = */ app_location_t::RX,
    /*.desired_menu_position = */ 6,

    /*.m4_app_tag = portapack::spi_flash::image_tag_ais */ {'P', 'A', 'I', 'S'},
    /*.m4_app_offset = */ 0x00000000,
};
}
