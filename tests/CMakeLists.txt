add_executable(fast_math_test fast_log_test.cpp)
target_include_directories(fast_math_test PRIVATE ${PROJECT_SOURCE_DIR})
add_test(NAME fast_math_test COMMAND fast_math_test)

add_executable(map_projection_test map_projection_test.cpp)
target_include_directories(map_projection_test PRIVATE ${PROJECT_SOURCE_DIR} ${PROJECT_SOURCE_DIR}/src/common)
add_test(NAME map_projection_test COMMAND map_projection_test)

add_executable(rx_position_estimator_test rx_position_estimator_test.cpp ${PROJECT_SOURCE_DIR}/src/base/support/rx_position_estimator.cpp)
target_include_directories(rx_position_estimator_test PRIVATE ${PROJECT_SOURCE_DIR}/src/base/support ${PROJECT_SOURCE_DIR}/src/common)
add_test(NAME rx_position_estimator_test COMMAND rx_position_estimator_test)

add_executable(kml_writer_test kml_writer_test.cpp ${PROJECT_SOURCE_DIR}/src/base/support/kml_writer.cpp ${PROJECT_SOURCE_DIR}/src/base/support/rx_position_estimator.cpp)
target_include_directories(kml_writer_test PRIVATE ${PROJECT_SOURCE_DIR}/src/base/support ${PROJECT_SOURCE_DIR}/src/common)
target_link_libraries(kml_writer_test PRIVATE Qt6::Core Qt6::Gui)
add_test(NAME kml_writer_test COMMAND kml_writer_test)

add_executable(spi_decoder_test spi_decoder_test.cpp ${PROJECT_SOURCE_DIR}/src/base/backend/data/spi/spi_decoder.cpp)
target_include_directories(spi_decoder_test PRIVATE ${PROJECT_SOURCE_DIR}/src/base/backend/data/spi ${PROJECT_SOURCE_DIR}/src/common)
target_link_libraries(spi_decoder_test PRIVATE Qt6::Core)
add_test(NAME spi_decoder_test COMMAND spi_decoder_test)

add_executable(setting_reset_test setting_reset_test.cpp ${PROJECT_SOURCE_DIR}/src/common/setting_helper.cpp)
target_include_directories(setting_reset_test PRIVATE ${PROJECT_SOURCE_DIR}/src/common)
target_link_libraries(setting_reset_test PRIVATE Qt6::Widgets)
add_test(NAME setting_reset_test COMMAND setting_reset_test)

add_executable(checkbox_state_test checkbox_state_test.cpp ${PROJECT_SOURCE_DIR}/src/common/setting_helper.cpp ${PROJECT_SOURCE_DIR}/resources.qrc)
target_include_directories(checkbox_state_test PRIVATE ${PROJECT_SOURCE_DIR}/src/common)
target_link_libraries(checkbox_state_test PRIVATE Qt6::Widgets)
add_test(NAME checkbox_state_test COMMAND checkbox_state_test)
set_tests_properties(checkbox_state_test PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen")

add_executable(pos_and_size_test pos_and_size_test.cpp ${PROJECT_SOURCE_DIR}/src/common/setting_helper.cpp)
target_include_directories(pos_and_size_test PRIVATE ${PROJECT_SOURCE_DIR}/src/common)
target_link_libraries(pos_and_size_test PRIVATE Qt6::Widgets)
add_test(NAME pos_and_size_test COMMAND pos_and_size_test)

add_executable(list_database_test list_database_test.cpp
        ${PROJECT_SOURCE_DIR}/src/base/database/dab_database.cpp
        ${PROJECT_SOURCE_DIR}/src/base/service_list/service_db.cpp
        ${PROJECT_SOURCE_DIR}/src/base/ensemble_list/ensemble_list_db.cpp)
target_include_directories(list_database_test PRIVATE ${PROJECT_SOURCE_DIR}/src/base/database ${PROJECT_SOURCE_DIR}/src/base/service_list
        ${PROJECT_SOURCE_DIR}/src/base/ensemble_list ${PROJECT_SOURCE_DIR}/src/base/main ${PROJECT_SOURCE_DIR}/src/common)
target_link_libraries(list_database_test PRIVATE Qt6::Widgets Qt6::Sql)
add_test(NAME list_database_test COMMAND list_database_test)
set_tests_properties(list_database_test PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen")

add_executable(ensemble_list_filter_proxy_test ensemble_list_filter_proxy_test.cpp)
target_include_directories(ensemble_list_filter_proxy_test PRIVATE ${PROJECT_SOURCE_DIR}/src/base/ensemble_list ${PROJECT_SOURCE_DIR}/src/common)
target_link_libraries(ensemble_list_filter_proxy_test PRIVATE Qt6::Widgets)
add_test(NAME ensemble_list_filter_proxy_test COMMAND ensemble_list_filter_proxy_test)
set_tests_properties(ensemble_list_filter_proxy_test PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen")

add_executable(itu_regions_test itu_regions_test.cpp ${PROJECT_SOURCE_DIR}/src/base/support/itu_regions.cpp)
target_include_directories(itu_regions_test PRIVATE ${PROJECT_SOURCE_DIR}/src/base/support ${PROJECT_SOURCE_DIR}/src/common)
target_compile_definitions(itu_regions_test PRIVATE DABSTAR_SOURCE_DIR="${PROJECT_SOURCE_DIR}")
target_link_libraries(itu_regions_test PRIVATE Qt6::Core)
add_test(NAME itu_regions_test COMMAND itu_regions_test)

add_executable(band_handler_test band_handler_test.cpp ${PROJECT_SOURCE_DIR}/src/base/support/band_handler.cpp ${PROJECT_SOURCE_DIR}/src/base/support/band_handler.h)
target_include_directories(band_handler_test PRIVATE ${PROJECT_SOURCE_DIR}/src/base/support ${PROJECT_SOURCE_DIR}/src/common)
target_link_libraries(band_handler_test PRIVATE Qt6::Widgets Qt6::Xml)
add_test(NAME band_handler_test COMMAND band_handler_test)

add_executable(signal_bars_test signal_bars_test.cpp)
target_include_directories(signal_bars_test PRIVATE ${PROJECT_SOURCE_DIR}/src/base/support ${PROJECT_SOURCE_DIR}/src/common)
target_link_libraries(signal_bars_test PRIVATE Qt6::Widgets)
add_test(NAME signal_bars_test COMMAND signal_bars_test)

add_executable(logo_cache_test logo_cache_test.cpp ${PROJECT_SOURCE_DIR}/src/base/support/logo_cache.cpp)
target_include_directories(logo_cache_test PRIVATE ${PROJECT_SOURCE_DIR}/src/base/support ${PROJECT_SOURCE_DIR}/src/common)
target_link_libraries(logo_cache_test PRIVATE Qt6::Gui)
add_test(NAME logo_cache_test COMMAND logo_cache_test)
set_tests_properties(logo_cache_test PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen")

add_executable(packet_assembler_test packet_assembler_test.cpp ${PROJECT_SOURCE_DIR}/src/base/backend/data/packet_assembler.cpp)
target_include_directories(packet_assembler_test PRIVATE ${PROJECT_SOURCE_DIR}/src/base/backend/data ${PROJECT_SOURCE_DIR}/src/base/main ${PROJECT_SOURCE_DIR}/src/common)
add_test(NAME packet_assembler_test COMMAND packet_assembler_test)

add_executable(logo_initials_test logo_initials_test.cpp ${PROJECT_SOURCE_DIR}/src/base/support/gui_helpers.cpp)
target_include_directories(logo_initials_test PRIVATE ${PROJECT_SOURCE_DIR}/src/base/support ${PROJECT_SOURCE_DIR}/src/common)
target_link_libraries(logo_initials_test PRIVATE Qt6::Gui)
add_test(NAME logo_initials_test COMMAND logo_initials_test)

add_executable(elided_label_test elided_label_test.cpp ${PROJECT_SOURCE_DIR}/src/common/elided_label.cpp ${PROJECT_SOURCE_DIR}/src/common/path_elider.cpp)
target_include_directories(elided_label_test PRIVATE ${PROJECT_SOURCE_DIR}/src/common)
target_link_libraries(elided_label_test PRIVATE Qt6::Widgets)
add_test(NAME elided_label_test COMMAND elided_label_test)

add_executable(path_elider_test path_elider_test.cpp ${PROJECT_SOURCE_DIR}/src/common/path_elider.cpp)
target_include_directories(path_elider_test PRIVATE ${PROJECT_SOURCE_DIR}/src/common)
target_link_libraries(path_elider_test PRIVATE Qt6::Gui)
add_test(NAME path_elider_test COMMAND path_elider_test)

add_executable(epg_cache_test epg_cache_test.cpp ${PROJECT_SOURCE_DIR}/src/base/main/epg_cache.cpp)
target_include_directories(epg_cache_test PRIVATE ${PROJECT_SOURCE_DIR}/src/base/main ${PROJECT_SOURCE_DIR}/src/base/backend/data/mot ${PROJECT_SOURCE_DIR}/src/common)
target_link_libraries(epg_cache_test PRIVATE Qt6::Core)
add_test(NAME epg_cache_test COMMAND epg_cache_test)

add_executable(epg_xmltv_test epg_xmltv_test.cpp ${PROJECT_SOURCE_DIR}/src/base/main/epg_xmltv.cpp)
target_include_directories(epg_xmltv_test PRIVATE ${PROJECT_SOURCE_DIR}/src/base/main ${PROJECT_SOURCE_DIR}/src/base/backend/data/spi ${PROJECT_SOURCE_DIR}/src/common)
target_link_libraries(epg_xmltv_test PRIVATE Qt6::Core)
add_test(NAME epg_xmltv_test COMMAND epg_xmltv_test)

add_executable(mot_file_type_test mot_file_type_test.cpp ${PROJECT_SOURCE_DIR}/src/base/main/mot_file_type.cpp)
target_include_directories(mot_file_type_test PRIVATE ${PROJECT_SOURCE_DIR}/src/base/main ${PROJECT_SOURCE_DIR}/src/common)
target_link_libraries(mot_file_type_test PRIVATE Qt6::Gui)
add_test(NAME mot_file_type_test COMMAND mot_file_type_test)
set_tests_properties(mot_file_type_test PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen")

add_executable(slide_store_test slide_store_test.cpp ${PROJECT_SOURCE_DIR}/src/base/main/slide_store.cpp)
target_include_directories(slide_store_test PRIVATE ${PROJECT_SOURCE_DIR}/src/base/main ${PROJECT_SOURCE_DIR}/src/common)
target_link_libraries(slide_store_test PRIVATE Qt6::Core)
add_test(NAME slide_store_test COMMAND slide_store_test)

add_executable(loudness_analyzer_test loudness_analyzer_test.cpp ${PROJECT_SOURCE_DIR}/src/base/audio/loudness_analyzer.cpp)
target_include_directories(loudness_analyzer_test PRIVATE ${PROJECT_SOURCE_DIR}/src/base/audio ${PROJECT_SOURCE_DIR}/src/common)
add_test(NAME loudness_analyzer_test COMMAND loudness_analyzer_test)

add_executable(audio_leveler_test audio_leveler_test.cpp ${PROJECT_SOURCE_DIR}/src/base/audio/audio_leveler.cpp ${PROJECT_SOURCE_DIR}/src/base/audio/loudness_analyzer.cpp)
target_include_directories(audio_leveler_test PRIVATE ${PROJECT_SOURCE_DIR}/src/base/audio ${PROJECT_SOURCE_DIR}/src/common)
add_test(NAME audio_leveler_test COMMAND audio_leveler_test)

add_executable(audio_effects_test audio_effects_test.cpp ${PROJECT_SOURCE_DIR}/src/base/audio/audio_effects.cpp ${PROJECT_SOURCE_DIR}/src/base/audio/reverb.cpp)
target_include_directories(audio_effects_test PRIVATE ${PROJECT_SOURCE_DIR}/src/base/audio ${PROJECT_SOURCE_DIR}/src/common)
add_test(NAME audio_effects_test COMMAND audio_effects_test)

add_executable(epg_manager_test epg_manager_test.cpp ${PROJECT_SOURCE_DIR}/src/base/main/epg_manager.cpp ${PROJECT_SOURCE_DIR}/src/base/backend/data/spi/spi_decoder.cpp)
target_include_directories(epg_manager_test PRIVATE ${PROJECT_SOURCE_DIR}/src/base/main ${PROJECT_SOURCE_DIR}/src/base/backend/data/mot ${PROJECT_SOURCE_DIR}/src/base/backend/data/spi ${PROJECT_SOURCE_DIR}/src/common ${PROJECT_SOURCE_DIR}/src/base)
# Use the same zlib lookup as src/base. A plain find_package(ZLIB) would pick up cmake/Modules/Findzlib.cmake on
# case-insensitive file systems (Windows), which does not provide the ZLIB::ZLIB target.
search_for_library(ZLIB zlib)
target_include_directories(epg_manager_test PRIVATE ${ZLIB_INCLUDE_DIRS})
target_link_directories(epg_manager_test PRIVATE ${ZLIB_LIBRARY_DIRS})
target_link_libraries(epg_manager_test PRIVATE Qt6::Widgets ${ZLIB_LIBRARIES})
add_test(NAME epg_manager_test COMMAND epg_manager_test)
set_tests_properties(epg_manager_test PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen")

# built from the needed sources only: linking the static base library would pull in the whole application (via the
# combined moc object of AUTOMOC, which references e.g. DabRadio) and with it the device library
add_executable(epg_viewer_layout_test epg_viewer_layout_test.cpp
        ${PROJECT_SOURCE_DIR}/src/base/support/epg_viewer.cpp
        ${PROJECT_SOURCE_DIR}/src/base/support/gui_helpers.cpp
        ${PROJECT_SOURCE_DIR}/src/base/support/logo_cache.cpp
        ${PROJECT_SOURCE_DIR}/src/base/main/epg_manager.cpp
        ${PROJECT_SOURCE_DIR}/src/base/backend/data/spi/spi_decoder.cpp
        ${PROJECT_SOURCE_DIR}/src/common/setting_helper.cpp)
target_include_directories(epg_viewer_layout_test PRIVATE ${PROJECT_SOURCE_DIR}/src/base/support ${PROJECT_SOURCE_DIR}/src/base/main
        ${PROJECT_SOURCE_DIR}/src/base/backend/data/mot ${PROJECT_SOURCE_DIR}/src/base/backend/data/spi ${PROJECT_SOURCE_DIR}/src/common
        ${PROJECT_SOURCE_DIR}/src/base ${ZLIB_INCLUDE_DIRS})
target_link_directories(epg_viewer_layout_test PRIVATE ${ZLIB_LIBRARY_DIRS})
target_link_libraries(epg_viewer_layout_test PRIVATE Qt6::Widgets ${ZLIB_LIBRARIES})
add_test(NAME epg_viewer_layout_test COMMAND epg_viewer_layout_test)
set_tests_properties(epg_viewer_layout_test PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen")

add_executable(dl_plus_test dl_plus_test.cpp ${PROJECT_SOURCE_DIR}/src/base/backend/data/dl_plus.cpp)
target_include_directories(dl_plus_test PRIVATE ${PROJECT_SOURCE_DIR}/src/base/backend/data ${PROJECT_SOURCE_DIR}/src/common)
target_link_libraries(dl_plus_test PRIVATE Qt6::Core)
add_test(NAME dl_plus_test COMMAND dl_plus_test)

add_executable(marquee_label_test marquee_label_test.cpp ${PROJECT_SOURCE_DIR}/src/common/marquee_label.cpp)
target_include_directories(marquee_label_test PRIVATE ${PROJECT_SOURCE_DIR}/src/common)
target_link_libraries(marquee_label_test PRIVATE Qt6::Widgets)
add_test(NAME marquee_label_test COMMAND marquee_label_test)

add_executable(link_helper_test link_helper_test.cpp ${PROJECT_SOURCE_DIR}/src/base/support/gui_helpers.cpp)
target_include_directories(link_helper_test PRIVATE ${PROJECT_SOURCE_DIR}/src/base/support ${PROJECT_SOURCE_DIR}/src/common)
target_link_libraries(link_helper_test PRIVATE Qt6::Gui)
add_test(NAME link_helper_test COMMAND link_helper_test)

add_executable(coherent_demod_test coherent_demod_test.cpp ${PROJECT_SOURCE_DIR}/src/base/ofdm/coherent_demod.cpp)
target_include_directories(coherent_demod_test PRIVATE ${PROJECT_SOURCE_DIR}/src/base/ofdm ${PROJECT_SOURCE_DIR}/src/common ${FFTW3F_INCLUDE_DIRS})
target_link_libraries(coherent_demod_test PRIVATE Qt6::Core ${FFTW3F_LIBRARIES})
add_test(NAME coherent_demod_test COMMAND coherent_demod_test)
# the channels which need many frames, skip them with "ctest -LE long"
add_test(NAME coherent_demod_long_test COMMAND coherent_demod_test --long)
set_tests_properties(coherent_demod_long_test PROPERTIES LABELS long)

add_executable(phasetable_test phasetable_test.cpp)
target_include_directories(phasetable_test PRIVATE ${PROJECT_SOURCE_DIR}/src/base/ofdm ${PROJECT_SOURCE_DIR}/src/common)
target_link_libraries(phasetable_test PRIVATE Qt6::Core)
add_test(NAME phasetable_test COMMAND phasetable_test)

add_executable(mean_filter_test mean_filter_test.cpp)
target_include_directories(mean_filter_test PRIVATE ${PROJECT_SOURCE_DIR}/src/common)
add_test(NAME mean_filter_test COMMAND mean_filter_test)

add_executable(app_version_test app_version_test.cpp)
target_include_directories(app_version_test PRIVATE ${PROJECT_SOURCE_DIR}/src/base/update ${PROJECT_SOURCE_DIR}/src/common)
target_link_libraries(app_version_test PRIVATE Qt6::Core)
add_test(NAME app_version_test COMMAND app_version_test)

add_executable(fpad_test fpad_test.cpp)
target_include_directories(fpad_test PRIVATE ${PROJECT_SOURCE_DIR}/src/base/backend/data ${PROJECT_SOURCE_DIR}/src/common)
add_test(NAME fpad_test COMMAND fpad_test)

add_executable(library_locator_test library_locator_test.cpp ${PROJECT_SOURCE_DIR}/src/common/library_locator.cpp)
target_include_directories(library_locator_test PRIVATE ${PROJECT_SOURCE_DIR}/src/common)
target_link_libraries(library_locator_test PRIVATE Qt6::Core)
add_test(NAME library_locator_test COMMAND library_locator_test)

add_executable(tooltip_translation_test tooltip_translation_test.cpp ${PROJECT_SOURCE_DIR}/src/common/tooltip_translation.cpp)
target_include_directories(tooltip_translation_test PRIVATE ${PROJECT_SOURCE_DIR}/src/common)
target_compile_definitions(tooltip_translation_test PRIVATE DABSTAR_SOURCE_DIR="${PROJECT_SOURCE_DIR}")
target_link_libraries(tooltip_translation_test PRIVATE Qt6::Core)
add_test(NAME tooltip_translation_test COMMAND tooltip_translation_test)

add_executable(service_following_test service_following_test.cpp ${PROJECT_SOURCE_DIR}/src/base/decoder/service_following.cpp)
target_include_directories(service_following_test PRIVATE ${PROJECT_SOURCE_DIR}/src/base/decoder ${PROJECT_SOURCE_DIR}/src/base/main ${PROJECT_SOURCE_DIR}/src/common)
target_link_libraries(service_following_test PRIVATE Qt6::Core)
add_test(NAME service_following_test COMMAND service_following_test)

add_executable(announcement_tracker_test announcement_tracker_test.cpp ${PROJECT_SOURCE_DIR}/src/base/decoder/announcement_tracker.cpp)
target_include_directories(announcement_tracker_test PRIVATE ${PROJECT_SOURCE_DIR}/src/base/decoder ${PROJECT_SOURCE_DIR}/src/common)
target_link_libraries(announcement_tracker_test PRIVATE Qt6::Core)
add_test(NAME announcement_tracker_test COMMAND announcement_tracker_test)

add_executable(charsets_test charsets_test.cpp ${PROJECT_SOURCE_DIR}/src/base/backend/charsets.cpp)
target_include_directories(charsets_test PRIVATE ${PROJECT_SOURCE_DIR}/src/base/backend ${PROJECT_SOURCE_DIR}/src/common)
target_link_libraries(charsets_test PRIVATE Qt6::Core)
add_test(NAME charsets_test COMMAND charsets_test)

find_package(Threads REQUIRED)
add_executable(file_pacer_test file_pacer_test.cpp ${PROJECT_SOURCE_DIR}/src/devices/filereaders/filereader/file_pacer.cpp)
target_include_directories(file_pacer_test PRIVATE ${PROJECT_SOURCE_DIR}/src/devices/filereaders/filereader ${PROJECT_SOURCE_DIR}/src/common)
target_link_libraries(file_pacer_test PRIVATE Threads::Threads)
add_test(NAME file_pacer_test COMMAND file_pacer_test)

add_executable(deep_scan_collector_test deep_scan_collector_test.cpp ${PROJECT_SOURCE_DIR}/src/base/main/deep_scan_collector.cpp
        ${PROJECT_SOURCE_DIR}/src/base/main/deep_scan_collector.h ${PROJECT_SOURCE_DIR}/src/base/backend/service_data_sink.h
        ${PROJECT_SOURCE_DIR}/src/base/backend/data/dl_plus.cpp)
target_include_directories(deep_scan_collector_test PRIVATE ${PROJECT_SOURCE_DIR}/src/base/main ${PROJECT_SOURCE_DIR}/src/base/backend
        ${PROJECT_SOURCE_DIR}/src/base/backend/data ${PROJECT_SOURCE_DIR}/src/base/ofdm ${PROJECT_SOURCE_DIR}/src/common ${FFTW3F_INCLUDE_DIRS})
target_link_libraries(deep_scan_collector_test PRIVATE Qt6::Core)
add_test(NAME deep_scan_collector_test COMMAND deep_scan_collector_test)
