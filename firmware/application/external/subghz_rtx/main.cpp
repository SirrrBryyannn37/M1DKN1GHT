/*
 * M1DKN1GHT SubGHz RTX - Live Sub-GHz Sniff + GPS Tag + Clone / Fuzz Lab Transceiver
 */
#include "ui.hpp"
#include "ui_subghz_rtx.hpp"
#include "ui_navigation.hpp"
#include "external_app.hpp"

namespace ui::external_app::subghz_rtx {
void initialize_app(ui::NavigationView& nav) {
    nav.push<SubGhzRtxView>();
}
}  // namespace ui::external_app::subghz_rtx

extern "C" {

__attribute__((section(".external_app.app_subghz_rtx.application_information"), used))
application_information_t _application_information_subghz_rtx = {
    /*.memory_location = */ (uint8_t*)0x00000000,
    /*.externalAppEntry = */ ui::external_app::subghz_rtx::initialize_app,
    /*.header_version = */ CURRENT_HEADER_VERSION,
    /*.app_version = */ VERSION_MD5,

    /*.app_name = */ "SubG RTX",
    /*.bitmap_data = */ {
        0x00, 0x00, 0x18, 0x18, 0x3C, 0x3C, 0x66, 0x66,
        0xC3, 0xC3, 0x18, 0x18, 0x3C, 0x3C, 0x7E, 0x7E,
        0x7E, 0x7E, 0x3C, 0x3C, 0x18, 0x18, 0xC3, 0xC3,
        0x66, 0x66, 0x3C, 0x3C, 0x18, 0x18, 0x00, 0x00
    },
    /*.icon_color = */ ui::Color(255, 68, 52).v,
    /*.menu_location = */ app_location_t::TRX,
    /*.desired_menu_position = */ 1,

    // PSGD (29,688 B) > POOK (8 KB) -> zero M4/M0 SRAM overlap
    /*.m4_app_tag = portapack::spi_flash::image_tag_subghzd */ {'P', 'S', 'G', 'D'},
    /*.m4_app_offset = */ 0x00000000,
};
}
