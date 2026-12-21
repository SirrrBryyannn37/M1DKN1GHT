/*
 * M1DKN1GHT RFID Ops - Full Copy -> Vault -> TX/Emulate/Loop/Fuzz RFID & NFC Transceiver
 */
#include "ui.hpp"
#include "ui_rfid_ops.hpp"
#include "ui_navigation.hpp"
#include "external_app.hpp"

namespace ui::external_app::rfid_ops {
void initialize_app(ui::NavigationView& nav) {
    nav.push<RfidOpsView>();
}
}  // namespace ui::external_app::rfid_ops

extern "C" {

__attribute__((section(".external_app.app_rfid_ops.application_information"), used))
application_information_t _application_information_rfid_ops = {
    /*.memory_location = */ (uint8_t*)0x00000000,
    /*.externalAppEntry = */ ui::external_app::rfid_ops::initialize_app,
    /*.header_version = */ CURRENT_HEADER_VERSION,
    /*.app_version = */ VERSION_MD5,

    /*.app_name = */ "RFID RTX",
    /*.bitmap_data = */ {
        0x00, 0x00, 0x7F, 0xFE, 0x80, 0x01, 0x9E, 0x09,
        0xA1, 0x15, 0xA4, 0x25, 0xA9, 0x25, 0xA9, 0x25,
        0xA4, 0x25, 0xA1, 0x15, 0x9E, 0x09, 0x80, 0x01,
        0x7F, 0xFE, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00
    },
    /*.icon_color = */ ui::Color(92, 212, 255).v,
    /*.menu_location = */ app_location_t::TRX,
    /*.desired_menu_position = */ 1,

    // PREP (21,124 B) >= PCAP (19,680 B) >= POOK (8 KB) -> zero M4/M0 overlap + 19.8 KB code budget!
    /*.m4_app_tag = portapack::spi_flash::image_tag_replay */ {'P', 'R', 'E', 'P'},
    /*.m4_app_offset = */ 0x00000000,
};
}
