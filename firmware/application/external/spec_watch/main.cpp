/*
 * M1DKN1GHT Spec Watch - 24/7 Baseline RF Anomaly & Covert Burst Sentinel (100% Passive RX)
 */
#include "ui.hpp"
#include "ui_spec_watch.hpp"
#include "ui_navigation.hpp"
#include "external_app.hpp"

namespace ui::external_app::spec_watch {
void initialize_app(ui::NavigationView& nav) {
    nav.push<SpecWatchView>();
}
}  // namespace ui::external_app::spec_watch

extern "C" {

__attribute__((section(".external_app.app_spec_watch.application_information"), used))
application_information_t _application_information_spec_watch = {
    /*.memory_location = */ (uint8_t*)0x00000000,
    /*.externalAppEntry = */ ui::external_app::spec_watch::initialize_app,
    /*.header_version = */ CURRENT_HEADER_VERSION,
    /*.app_version = */ VERSION_MD5,

    /*.app_name = */ "Spec Watch",
    /*.bitmap_data = */ {
        0x07, 0xE0, 0x18, 0x18, 0x20, 0x04, 0x47, 0xE2,
        0x48, 0x12, 0x93, 0xC9, 0x94, 0x29, 0x95, 0xA9,
        0x94, 0x29, 0x93, 0xC9, 0x48, 0x12, 0x47, 0xE2,
        0x20, 0x04, 0x18, 0x18, 0x07, 0xE0, 0x00, 0x00
    },
    /*.icon_color = */ ui::Color(36, 152, 255).v,
    /*.menu_location = */ app_location_t::RX,
    /*.desired_menu_position = */ 3,

    /*.m4_app_tag = portapack::spi_flash::image_tag_capture */ {'P', 'C', 'A', 'P'},
    /*.m4_app_offset = */ 0x00000000,
};
}
