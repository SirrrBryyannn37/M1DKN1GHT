/*
 * M1DKN1GHT FSK/TPMS RTX - TPMS Clone/Spoof + RTTY 2-Way + Raw CC1101/RFM69 2-FSK Transceiver
 */
#include "ui.hpp"
#include "ui_fsk_rtx.hpp"
#include "ui_navigation.hpp"
#include "external_app.hpp"

namespace ui::external_app::fsk_rtx {
void initialize_app(ui::NavigationView& nav) {
    nav.push<FskRtxView>();
}
}  // namespace ui::external_app::fsk_rtx

extern "C" {

__attribute__((section(".external_app.app_fsk_rtx.application_information"), used))
application_information_t _application_information_fsk_rtx = {
    /*.memory_location = */ (uint8_t*)0x00000000,
    /*.externalAppEntry = */ ui::external_app::fsk_rtx::initialize_app,
    /*.header_version = */ CURRENT_HEADER_VERSION,
    /*.app_version = */ VERSION_MD5,

    /*.app_name = */ "FSK/TPMS",
    /*.bitmap_data = */ {
        0x00, 0x00, 0x3C, 0x3C, 0x42, 0x42, 0x99, 0x99,
        0xA5, 0xA5, 0x99, 0x99, 0x42, 0x42, 0x3C, 0x3C,
        0x18, 0x18, 0x3C, 0x3C, 0x7E, 0x7E, 0x3C, 0x3C,
        0x18, 0x18, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00
    },
    /*.icon_color = */ ui::Color(255, 68, 52).v,
    /*.menu_location = */ app_location_t::TRX,
    /*.desired_menu_position = */ 3,

    // PFSR (24,500 B) >= PRTR (16.1K) >= PTPM (15.5K) >= PFSK/POOK/PRTT
    /*.m4_app_tag = portapack::spi_flash::image_tag_fskrx */ {'P', 'F', 'S', 'R'},
    /*.m4_app_offset = */ 0x00000000,
};
}
