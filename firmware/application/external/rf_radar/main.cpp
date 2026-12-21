/*
 * ARMED-GHOST-v7 RF Radar External App (360-deg Directional Bearing & Proximity Scope)
 */
#include "ui.hpp"
#include "ui_rf_radar.hpp"
#include "ui_navigation.hpp"
#include "external_app.hpp"

namespace ui::external_app::rf_radar {
void initialize_app(ui::NavigationView& nav) {
    nav.push<RfRadarView>();
}
}  // namespace ui::external_app::rf_radar

extern "C" {
__attribute__((section(".external_app.app_rf_radar.application_information"), used))
application_information_t _application_information_rf_radar = {
    /*.memory_location = */ (uint8_t*)0x00000000,
    /*.externalAppEntry = */ ui::external_app::rf_radar::initialize_app,
    /*.header_version = */ CURRENT_HEADER_VERSION,
    /*.app_version = */ VERSION_MD5,

    /*.app_name = */ "RF Radar",
    /*.bitmap_data = */ {
        0x07, 0xE0, 0x18, 0x18, 0x20, 0x04, 0x43, 0xC2,
        0x44, 0x22, 0x89, 0x91, 0x92, 0x49, 0x95, 0xA9,
        0x95, 0xA9, 0x92, 0x49, 0x89, 0x91, 0x44, 0x22,
        0x43, 0xC2, 0x20, 0x04, 0x18, 0x18, 0x07, 0xE0
    },
    /*.icon_color = */ ui::Color::green().v,
    /*.menu_location = */ app_location_t::RX,
    /*.desired_menu_position = */ 6,

    /*.m4_app_tag = portapack::spi_flash::image_tag_capture */ {'P', 'C', 'A', 'P'},
    /*.m4_app_offset = */ 0x00000000,
};
}
