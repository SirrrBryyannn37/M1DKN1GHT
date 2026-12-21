/*
 * M1DKN1GHT EmgComms - 2-Way Emergency Voice PTT & Off-Grid APRS Text Transceiver
 */
#include "ui.hpp"
#include "ui_emg_comms.hpp"
#include "ui_navigation.hpp"
#include "external_app.hpp"

namespace ui::external_app::emg_comms {
void initialize_app(ui::NavigationView& nav) {
    nav.push<EmgCommsView>();
}
}  // namespace ui::external_app::emg_comms

extern "C" {

__attribute__((section(".external_app.app_emg_comms.application_information"), used))
application_information_t _application_information_emg_comms = {
    /*.memory_location = */ (uint8_t*)0x00000000,
    /*.externalAppEntry = */ ui::external_app::emg_comms::initialize_app,
    /*.header_version = */ CURRENT_HEADER_VERSION,
    /*.app_version = */ VERSION_MD5,

    /*.app_name = */ "EmgComms",
    /*.bitmap_data = */ {
        0x00, 0x00, 0x07, 0xE0, 0x1F, 0xF8, 0x38, 0x1C,
        0x70, 0x0E, 0x60, 0x06, 0x61, 0x86, 0x63, 0xC6,
        0x63, 0xC6, 0x61, 0x86, 0x70, 0x0E, 0x3C, 0x3C,
        0x1F, 0xF8, 0x07, 0xE0, 0x00, 0x00, 0x00, 0x00
    },
    /*.icon_color = */ ui::Color(92, 212, 255).v,
    /*.menu_location = */ app_location_t::TRX,
    /*.desired_menu_position = */ 0,

    /*.m4_app_tag = portapack::spi_flash::image_tag_am_audio */ {'P', 'A', 'M', 'A'},  // Covers PAMA/PNFM/PMTX/PAPR/PATX
    /*.m4_app_offset = */ 0x00000000,
};
}
