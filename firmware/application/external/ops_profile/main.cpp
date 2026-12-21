/*
 * ARMED-GHOST-v7 OpsProfile External App (1-Tap Field Mode & TSCM Quick-Launch Hub)
 */
#include "ui.hpp"
#include "ui_ops_profile.hpp"
#include "ui_navigation.hpp"
#include "external_app.hpp"

namespace ui::external_app::ops_profile {
void initialize_app(ui::NavigationView& nav) {
    nav.push<OpsProfileView>();
}
}  // namespace ui::external_app::ops_profile

extern "C" {
__attribute__((section(".external_app.app_ops_profile.application_information"), used))
application_information_t _application_information_ops_profile = {
    /*.memory_location = */ (uint8_t*)0x00000000,
    /*.externalAppEntry = */ ui::external_app::ops_profile::initialize_app,
    /*.header_version = */ CURRENT_HEADER_VERSION,
    /*.app_version = */ VERSION_MD5,

    /*.app_name = */ "HornetDeck",
    /*.bitmap_data = */ {
        0x07, 0xE0, 0x1F, 0xF8, 0x38, 0x1C, 0x60, 0x06,
        0x63, 0xC6, 0xC6, 0x63, 0xC4, 0x23, 0xCF, 0xF3,
        0xCF, 0xF3, 0xC4, 0x23, 0xC6, 0x63, 0x63, 0xC6,
        0x60, 0x06, 0x38, 0x1C, 0x1F, 0xF8, 0x07, 0xE0
    },
    /*.icon_color = */ ui::Color(255, 176, 0).v,
    /*.menu_location = */ app_location_t::UTILITIES,
    /*.desired_menu_position = */ 1,

    /*.m4_app_tag = portapack::spi_flash::image_tag_none */ {0, 0, 0, 0},
    /*.m4_app_offset = */ 0x00000000,
};
}
