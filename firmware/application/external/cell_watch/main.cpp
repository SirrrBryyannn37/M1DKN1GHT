/*
 * M1DKN1GHT Cell & GNSS Watch - Passive Cellular IMSI-Catcher Anomaly & GPS L1 Spoof/Jam Detector
 */
#include "ui.hpp"
#include "ui_cell_watch.hpp"
#include "ui_navigation.hpp"
#include "external_app.hpp"

namespace ui::external_app::cell_watch {
void initialize_app(ui::NavigationView& nav) {
    nav.push<CellWatchView>();
}
}  // namespace ui::external_app::cell_watch

extern "C" {

__attribute__((section(".external_app.app_cell_watch.application_information"), used))
application_information_t _application_information_cell_watch = {
    /*.memory_location = */ (uint8_t*)0x00000000,
    /*.externalAppEntry = */ ui::external_app::cell_watch::initialize_app,
    /*.header_version = */ CURRENT_HEADER_VERSION,
    /*.app_version = */ VERSION_MD5,

    /*.app_name = */ "Cell/GNSS",
    /*.bitmap_data = */ {
        0x01, 0x80, 0x03, 0xC0, 0x0D, 0xB0, 0x11, 0x88,
        0x25, 0xA4, 0x49, 0x92, 0x11, 0x88, 0x01, 0x80,
        0x03, 0xC0, 0x03, 0xC0, 0x07, 0xE0, 0x06, 0x60,
        0x0C, 0x30, 0x18, 0x18, 0x3F, 0xFC, 0x00, 0x00
    },
    /*.icon_color = */ ui::Color(92, 212, 255).v,
    /*.menu_location = */ app_location_t::RX,
    /*.desired_menu_position = */ 4,

    /*.m4_app_tag = portapack::spi_flash::image_tag_capture */ {'P', 'C', 'A', 'P'},
    /*.m4_app_offset = */ 0x00000000,
};
}
