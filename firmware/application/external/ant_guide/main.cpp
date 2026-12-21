/*
 * ARMED-GHOST-v7 AntGuide External App (On-Device Antenna & Gain Advisor)
 */
#include "ui.hpp"
#include "ui_ant_guide.hpp"
#include "ui_navigation.hpp"
#include "external_app.hpp"

namespace ui::external_app::ant_guide {
void initialize_app(ui::NavigationView& nav) {
    nav.push<AntGuideView>();
}
}  // namespace ui::external_app::ant_guide

extern "C" {
__attribute__((section(".external_app.app_ant_guide.application_information"), used))
application_information_t _application_information_ant_guide = {
    /*.memory_location = */ (uint8_t*)0x00000000,
    /*.externalAppEntry = */ ui::external_app::ant_guide::initialize_app,
    /*.header_version = */ CURRENT_HEADER_VERSION,
    /*.app_version = */ VERSION_MD5,

    /*.app_name = */ "AntGuide",
    /*.bitmap_data = */ {
        0x01, 0x80, 0x09, 0x90, 0x25, 0xA4, 0x43, 0xC2,
        0x41, 0x82, 0x21, 0x84, 0x01, 0x80, 0x01, 0x80,
        0x01, 0x80, 0x01, 0x80, 0x01, 0x80, 0x03, 0xC0,
        0x07, 0xE0, 0x0F, 0xF0, 0x1F, 0xF8, 0x00, 0x00
    },
    /*.icon_color = */ ui::Color::cyan().v,
    /*.menu_location = */ app_location_t::UTILITIES,
    /*.desired_menu_position = */ 4,

    /*.m4_app_tag = portapack::spi_flash::image_tag_none */ {0, 0, 0, 0},
    /*.m4_app_offset = */ 0x00000000,
};
}
