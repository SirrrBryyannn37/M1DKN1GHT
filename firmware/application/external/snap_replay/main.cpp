/*
 * ARMED-GHOST-v9 SnapReplay - Unified 1-Screen IQ Capture, Waterfall & Instant Replay
 */

#include "ui.hpp"
#include "ui_snap_replay.hpp"
#include "ui_navigation.hpp"
#include "external_app.hpp"

namespace ui::external_app::snap_replay {
void initialize_app(ui::NavigationView& nav) {
    nav.push<SnapReplayView>();
}
}  // namespace ui::external_app::snap_replay

extern "C" {

__attribute__((section(".external_app.app_snap_replay.application_information"), used))
application_information_t _application_information_snap_replay = {
    /*.memory_location = */ (uint8_t*)0x00000000,
    /*.externalAppEntry = */ ui::external_app::snap_replay::initialize_app,
    /*.header_version = */ CURRENT_HEADER_VERSION,
    /*.app_version = */ VERSION_MD5,

    /*.app_name = */ "SnapReplay",
    /*.bitmap_data = */ {
        0x07, 0xE0, 0x1F, 0xF8, 0x38, 0x1C, 0x70, 0x06,
        0x60, 0x06, 0xC3, 0xC3, 0xC7, 0xE3, 0xC7, 0xE3,
        0xC7, 0xE3, 0xC3, 0xC3, 0x60, 0x06, 0x70, 0x06,
        0x38, 0x1C, 0x1F, 0xF8, 0x07, 0xE0, 0x00, 0x00
    },
    /*.icon_color = */ ui::Color(255, 128, 0).v,
    /*.menu_location = */ app_location_t::TRX,
    /*.desired_menu_position = */ 3,

    /*.m4_app_tag = portapack::spi_flash::image_tag_replay */ {'P', 'R', 'E', 'P'},  // PREP > PCAP so switching to Replay never overwrites app code
    /*.m4_app_offset = */ 0x00000000,
};
}
