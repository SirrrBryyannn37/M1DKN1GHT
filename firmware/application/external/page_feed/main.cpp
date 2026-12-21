/*
 * ARMED-GHOST-v9 PageFeed - Live Color-Coded POCSAG Dispatch Terminal
 */

#include "ui.hpp"
#include "ui_page_feed.hpp"
#include "ui_navigation.hpp"
#include "external_app.hpp"

namespace ui::external_app::page_feed {
void initialize_app(ui::NavigationView& nav) {
    nav.push<PageFeedView>();
}
}  // namespace ui::external_app::page_feed

extern "C" {

__attribute__((section(".external_app.app_page_feed.application_information"), used))
application_information_t _application_information_page_feed = {
    /*.memory_location = */ (uint8_t*)0x00000000,
    /*.externalAppEntry = */ ui::external_app::page_feed::initialize_app,
    /*.header_version = */ CURRENT_HEADER_VERSION,
    /*.app_version = */ VERSION_MD5,

    /*.app_name = */ "PageFeed",
    /*.bitmap_data = */ {
        0x00, 0x00, 0x7F, 0xFE, 0x80, 0x01, 0x9F, 0xF9,
        0x90, 0x09, 0x97, 0xC9, 0x90, 0x09, 0x9F, 0xE9,
        0x90, 0x09, 0x9F, 0xF9, 0x80, 0x01, 0x8C, 0x31,
        0x8C, 0x31, 0x80, 0x01, 0x7F, 0xFE, 0x00, 0x00
    },
    /*.icon_color = */ ui::Color::green().v,
    /*.menu_location = */ app_location_t::RX,
    /*.desired_menu_position = */ 8,

    /*.m4_app_tag = portapack::spi_flash::image_tag_pocsag2 */ {'P', 'P', 'O', '2'},
    /*.m4_app_offset = */ 0x00000000,
};
}
