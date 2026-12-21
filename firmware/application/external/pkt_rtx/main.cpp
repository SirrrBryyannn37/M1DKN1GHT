/*
 * M1DKN1GHT Packet RTX - Multi-Protocol POCSAG / 2-Tone / CW / AFSK 2-Way Lab Transceiver
 */
#include "ui.hpp"
#include "ui_pkt_rtx.hpp"
#include "ui_navigation.hpp"
#include "external_app.hpp"

namespace ui::external_app::pkt_rtx {
void initialize_app(ui::NavigationView& nav) {
    nav.push<PktRtxView>();
}
}  // namespace ui::external_app::pkt_rtx

extern "C" {

__attribute__((section(".external_app.app_pkt_rtx.application_information"), used))
application_information_t _application_information_pkt_rtx = {
    /*.memory_location = */ (uint8_t*)0x00000000,
    /*.externalAppEntry = */ ui::external_app::pkt_rtx::initialize_app,
    /*.header_version = */ CURRENT_HEADER_VERSION,
    /*.app_version = */ VERSION_MD5,

    /*.app_name = */ "Pkt RTX",
    /*.bitmap_data = */ {
        0x00, 0x00, 0x7E, 0x7E, 0x81, 0x81, 0x99, 0x99,
        0xA5, 0xA5, 0x81, 0x81, 0x7E, 0x7E, 0x18, 0x18,
        0x3C, 0x3C, 0x7E, 0x7E, 0x18, 0x18, 0x18, 0x18,
        0x3C, 0x3C, 0x7E, 0x7E, 0x00, 0x00, 0x00, 0x00
    },
    /*.icon_color = */ ui::Color(255, 68, 52).v,
    /*.menu_location = */ app_location_t::TRX,
    /*.desired_menu_position = */ 2,

    // PTNE (22,640 B) >= PNFM (22,432 B) >= PPO2 (18,648 B) >= PAFR (16,408 B) >= PFSK/PTON/PAFT
    /*.m4_app_tag = portapack::spi_flash::image_tag_tonedetect */ {'P', 'T', 'N', 'E'},
    /*.m4_app_offset = */ 0x00000000,
};
}
