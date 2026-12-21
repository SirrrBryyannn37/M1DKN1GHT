/*
 * M1DKN1GHT AutoSnatch RTX - Close-Call Auto-Snatch & Replay Transceiver
 */
#include "ui.hpp"
#include "ui_auto_snatch.hpp"
#include "ui_navigation.hpp"
#include "external_app.hpp"

namespace ui::external_app::auto_snatch {
void initialize_app(ui::NavigationView& nav) {
    nav.push<AutoSnatchView>();
}
}  // namespace ui::external_app::auto_snatch

extern "C" {

__attribute__((section(".external_app.app_auto_snatch.application_information"), used))
application_information_t _application_information_auto_snatch = {
    /*.memory_location = */ (uint8_t*)0x00000000,
    /*.externalAppEntry = */ ui::external_app::auto_snatch::initialize_app,
    /*.header_version = */ CURRENT_HEADER_VERSION,
    /*.app_version = */ VERSION_MD5,

    /*.app_name = */ "AutoSnatch",
    /*.bitmap_data = */ {
        0x01, 0x80, 0x03, 0xC0, 0x07, 0xE0, 0x0E, 0x70,
        0x1C, 0x38, 0x39, 0x9C, 0x73, 0xCE, 0xFF, 0xFF,
        0x73, 0xCE, 0x39, 0x9C, 0x1C, 0x38, 0x0E, 0x70,
        0x07, 0xE0, 0x03, 0xC0, 0x01, 0x80, 0x00, 0x00
    },
    /*.icon_color = */ ui::Color(92, 212, 255).v,
    /*.menu_location = */ app_location_t::TRX,
    /*.desired_menu_position = */ 3,

    // PREP (21,124 B) >= PCAP (19,680 B) -> zero M4/M0 SRAM overlap
    /*.m4_app_tag = portapack::spi_flash::image_tag_replay */ {'P', 'R', 'E', 'P'},
    /*.m4_app_offset = */ 0x00000000,
};
}
