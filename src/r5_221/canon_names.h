/* Canon's addresses and numbers by name. Written by tools/canon_names.py from config/canon_names.tsv: change them there. */
#ifndef R5_CANON_NAMES_H
#define R5_CANON_NAMES_H
#ifdef __ASSEMBLER__
#define CANON_FIXED(number) number /* the same on every firmware */
#else
#define CANON_FIXED(number) number##u
#endif
#ifndef CANON_LINKED /* an image for one firmware: the numbers of EOS R5 firmware 2.2.1 */
#define CANON_NUMBER(symbol, number) CANON_FIXED(number)
#define CANON_ASSERT(condition, text) _Static_assert(condition, text)
#elif defined(__ASSEMBLER__) /* an image for several firmwares: the linker knows the numbers */
#define CANON_NUMBER(symbol, number) symbol
#else
#define CANON_NUMBER(symbol, number) ((unsigned)symbol)
#define CANON_ASSERT(condition, text) _Static_assert(1, text) /* the build for one firmware has compared it */
/* The compiler may believe only what is true of Canon's memory: it changes, and only words are aligned. */
extern unsigned char canon_dialog_menu_page[];
extern unsigned char canon_dialog_number_page[];
extern unsigned char canon_dialog_line_page[];
extern unsigned char canon_dialog_count[];
extern unsigned char canon_picture_histogram[];
extern unsigned char canon_picture_close[];
extern unsigned char canon_setting_movie_size[];
extern unsigned char canon_setting_always_basic[];
extern unsigned char canon_setting_zebra[];
extern unsigned char canon_memory_lists_crc32[];
extern unsigned char canon_live_ring_next[];
extern unsigned char canon_reader_partner_of_ours[];
extern unsigned char canon_memory_area_last_region[];
extern unsigned char canon_fast_modes_known[];
extern unsigned char canon_shutter_context_count[];
extern unsigned char canon_free_memory_bytes[];
extern unsigned char canon_free_memory_start[];
extern unsigned char canon_resident_base[];
extern unsigned char canon_objects_start[];
extern unsigned char canon_firmware_sum[];
extern unsigned char canon_camera_switches_off[] __attribute__((aligned(4)));
extern unsigned char canon_error_number[] __attribute__((aligned(4)));
extern unsigned char canon_camera_heat[] __attribute__((aligned(4)));
extern unsigned char canon_memory_config[] __attribute__((aligned(4)));
extern unsigned char canon_memory_config_lock[] __attribute__((aligned(4)));
extern unsigned char canon_property_manager[] __attribute__((aligned(4)));
extern unsigned char canon_gui_queue[] __attribute__((aligned(4)));
extern unsigned char canon_live_path[] __attribute__((aligned(4)));
extern unsigned char canon_dialog_table[] __attribute__((aligned(4)));
extern unsigned char canon_live_ready_1[] __attribute__((aligned(4)));
extern unsigned char canon_memory_copy_channels[] __attribute__((aligned(4)));
extern unsigned char canon_memory_regions_waiting[] __attribute__((aligned(4)));
extern unsigned char canon_display_device[] __attribute__((aligned(4)));
extern unsigned char canon_gui_display[] __attribute__((aligned(4)));
extern unsigned char canon_gui_mode[] __attribute__((aligned(4)));
extern unsigned char canon_playback_images[] __attribute__((aligned(4)));
extern unsigned char canon_playback_waits[] __attribute__((aligned(4)));
extern unsigned char canon_uiope_mode[] __attribute__((aligned(4)));
extern unsigned char canon_movie_recorder[] __attribute__((aligned(4)));
extern unsigned char canon_job_state_main[] __attribute__((aligned(4)));
extern unsigned char canon_job_state_sub[] __attribute__((aligned(4)));
extern unsigned char canon_live_ready_2[] __attribute__((aligned(4)));
extern unsigned char canon_histogram_count[] __attribute__((aligned(4)));
extern unsigned char canon_live_frame_number[] __attribute__((aligned(4)));
extern unsigned char canon_drive_mode[] __attribute__((aligned(4)));
extern unsigned char canon_live_view_path[] __attribute__((aligned(4)));
extern unsigned char canon_histogram_ways[] __attribute__((aligned(4)));
extern unsigned char canon_histogram_way[] __attribute__((aligned(4)));
extern unsigned char canon_live_view_magnify_1[] __attribute__((aligned(4)));
extern unsigned char canon_live_view_magnify_2[] __attribute__((aligned(4)));
extern unsigned char canon_audio_context[] __attribute__((aligned(4)));
extern unsigned char canon_audioctrl[] __attribute__((aligned(4)));
extern unsigned char canon_audio_ic[] __attribute__((aligned(4)));
extern unsigned char canon_live_parameters[] __attribute__((aligned(4)));
extern unsigned char canon_display_masks[] __attribute__((aligned(4)));
extern unsigned char canon_dvctrl[] __attribute__((aligned(4)));
extern unsigned char canon_display_output[] __attribute__((aligned(4)));
extern unsigned char canon_display_memory_use[] __attribute__((aligned(4)));
extern unsigned char canon_live_trigger[] __attribute__((aligned(4)));
extern unsigned char canon_shutter_context[] __attribute__((aligned(4)));
extern unsigned char canon_dof_button[] __attribute__((aligned(4)));
extern unsigned char canon_memory_lists_loaded[] __attribute__((aligned(4)));
extern unsigned char canon_memory_rights_copy_1[] __attribute__((aligned(4)));
extern unsigned char canon_waveform_memory_right[] __attribute__((aligned(4)));
extern unsigned char canon_finder_memory_right[] __attribute__((aligned(4)));
extern unsigned char canon_rear_memory_right[] __attribute__((aligned(4)));
extern unsigned char canon_memory_rights_writer_2[] __attribute__((aligned(4)));
extern unsigned char canon_memory_rights_copy[] __attribute__((aligned(4)));
extern unsigned char canon_memory_rights_live[] __attribute__((aligned(4)));
extern unsigned char canon_memory_rights_reader[] __attribute__((aligned(4)));
extern unsigned char canon_logged_word_158d0[] __attribute__((aligned(4)));
extern unsigned char canon_live_view_dialog[] __attribute__((aligned(4)));
extern unsigned char canon_live_view_over[] __attribute__((aligned(4)));
extern unsigned char canon_live_dialogs_shown[] __attribute__((aligned(4)));
extern unsigned char canon_recording_state[] __attribute__((aligned(4)));
extern unsigned char canon_gui_settings[] __attribute__((aligned(4)));
extern unsigned char canon_menu_colours[] __attribute__((aligned(4)));
extern unsigned char canon_gui_develop_state[] __attribute__((aligned(4)));
extern unsigned char canon_playback_view[] __attribute__((aligned(4)));
extern unsigned char canon_playback_dialog[] __attribute__((aligned(4)));
extern unsigned char canon_playback_enlarged[] __attribute__((aligned(4)));
extern unsigned char canon_playback_player[] __attribute__((aligned(4)));
extern unsigned char canon_live_ready_3[] __attribute__((aligned(4)));
extern unsigned char canon_live_ring[] __attribute__((aligned(4)));
extern unsigned char canon_audio_output[] __attribute__((aligned(4)));
extern unsigned char canon_audio_icu_cache[] __attribute__((aligned(4)));
extern unsigned char canon_live_entry[] __attribute__((aligned(4)));
extern unsigned char canon_live_frame_at_work[] __attribute__((aligned(4)));
extern unsigned char canon_gui_timers[] __attribute__((aligned(4)));
extern unsigned char canon_dialog_tag[] __attribute__((aligned(4)));
extern unsigned char canon_gui_colours_ready[] __attribute__((aligned(4)));
extern unsigned char canon_gui_colours[] __attribute__((aligned(4)));
extern unsigned char canon_vmix_state[] __attribute__((aligned(4)));
extern unsigned char canon_highlight_alert[] __attribute__((aligned(4)));
extern unsigned char canon_live_units[] __attribute__((aligned(4)));
extern unsigned char canon_live_picture_kind[] __attribute__((aligned(4)));
extern unsigned char canon_live_port_use[] __attribute__((aligned(4)));
extern unsigned char canon_live_view_state[] __attribute__((aligned(4)));
extern unsigned char canon_draw_frame_request[] __attribute__((aligned(4)));
extern unsigned char canon_draw_frame_shown[] __attribute__((aligned(4)));
extern unsigned char canon_draw_frame_last[] __attribute__((aligned(4)));
extern unsigned char canon_draw_frame_canvas[] __attribute__((aligned(4)));
extern unsigned char canon_live_view_magnification[] __attribute__((aligned(4)));
extern unsigned char canon_histogram_dialog[] __attribute__((aligned(4)));
extern unsigned char canon_info_page[] __attribute__((aligned(4)));
extern unsigned char canon_reason_page[] __attribute__((aligned(4)));
extern unsigned char canon_menu_page_started[] __attribute__((aligned(4)));
extern unsigned char canon_playback_clip_open[] __attribute__((aligned(4)));
extern unsigned char canon_audio_ak_parameters[] __attribute__((aligned(4)));
extern unsigned char canon_audio_vaif_parameters[] __attribute__((aligned(4)));
extern unsigned char canon_writer_2_receivers[] __attribute__((aligned(4)));
extern unsigned char canon_waveform_receiver[] __attribute__((aligned(4)));
extern unsigned char canon_waveform_input[] __attribute__((aligned(4)));
extern unsigned char canon_logged_word_30830[] __attribute__((aligned(4)));
extern unsigned char canon_logged_word_30840[] __attribute__((aligned(4)));
extern unsigned char canon_live_reader_state[] __attribute__((aligned(4)));
extern unsigned char canon_live_reader_ends[] __attribute__((aligned(4)));
extern unsigned char canon_counter_receiver[] __attribute__((aligned(4)));
extern unsigned char canon_colour_job[] __attribute__((aligned(4)));
extern unsigned char canon_interrupt_handlers[] __attribute__((aligned(4)));
extern unsigned char canon_memory_regions_used[] __attribute__((aligned(4)));
extern unsigned char canon_display_memories[] __attribute__((aligned(4)));
extern unsigned char canon_playback_info_page[] __attribute__((aligned(4)));
extern unsigned char canon_playback_image[] __attribute__((aligned(4)));
extern unsigned char canon_playback_block[] __attribute__((aligned(4)));
extern unsigned char canon_playback_drawn[] __attribute__((aligned(4)));
extern unsigned char canon_renderer_slots[] __attribute__((aligned(4)));
extern unsigned char canon_vmix_outputs[] __attribute__((aligned(4)));
extern unsigned char canon_reader_partners[] __attribute__((aligned(4)));
extern unsigned char canon_reader_hold[] __attribute__((aligned(4)));
extern unsigned char canon_reader_end_receivers[] __attribute__((aligned(4)));
extern unsigned char canon_reader_stop_receiver[] __attribute__((aligned(4)));
extern unsigned char canon_live_picture_size[] __attribute__((aligned(4)));
extern unsigned char canon_info_pages[] __attribute__((aligned(4)));
extern unsigned char canon_unit_users[] __attribute__((aligned(4)));
extern unsigned char canon_draw_frame_objects[] __attribute__((aligned(4)));
extern unsigned char canon_hook_root_peer[];
extern unsigned char canon_hook_log_copy[];
extern unsigned char canon_hook_draw_frame[];
extern unsigned char canon_hook_gui_event[];
extern unsigned char canon_hook_develop_end[];
extern unsigned char canon_hook_recording_state[];
extern unsigned char canon_memcpy[];
extern unsigned char canon_hook_memory_lists[];
extern unsigned char canon_hook_lists_load[];
extern unsigned char canon_hook_waveform_open[];
extern unsigned char canon_hook_menu_start[];
extern unsigned char canon_hook_menu_text[];
extern unsigned char canon_hook_jpeg_encode[];
extern unsigned char canon_dialogs[];
extern unsigned char canon_movie_units[];
extern unsigned char canon_menu_starts[];
extern unsigned char canon_camif_check_ready[];
extern unsigned char canon_hook_root_peer_call_1[];
extern unsigned char canon_level_unit_set_range[];
extern unsigned char canon_level_unit_range_on[];
extern unsigned char canon_level_unit_set_colour[];
extern unsigned char canon_init_factory[];
extern unsigned char canon_log_copy_caller[];
extern unsigned char canon_memory_copy[];
extern unsigned char canon_hook_root_peer_call_2[];
extern unsigned char canon_memory_copy_channel[];
extern unsigned char canon_task_create[];
extern unsigned char canon_task_delete[];
extern unsigned char canon_task_start[];
extern unsigned char canon_draw_frame_clear[];
extern unsigned char canon_frame_object_make[];
extern unsigned char canon_frame_object_set[];
extern unsigned char canon_frame_object_show[];
extern unsigned char canon_gui_post_event[];
extern unsigned char canon_to_uncached[];
extern unsigned char canon_indev_develop_start[];
extern unsigned char canon_page_title_dialog[];
extern unsigned char canon_writer_receiver_set[];
extern unsigned char canon_writer_receiver_remove[];
extern unsigned char canon_writer_interrupt[];
extern unsigned char canon_waveform_interrupt[];
extern unsigned char canon_gui_release_file[];
extern unsigned char canon_page_focus[];
extern unsigned char canon_page_remove[];
extern unsigned char canon_page_make[];
extern unsigned char canon_page_frames[];
extern unsigned char canon_page_touch[];
extern unsigned char canon_page_rows[];
extern unsigned char canon_page_touch_fields[];
extern unsigned char canon_page_title[];
extern unsigned char canon_page_menu_field[];
extern unsigned char canon_page_show[];
extern unsigned char canon_page_dialog[];
extern unsigned char canon_page_list_opens[];
extern unsigned char canon_page_list_closes[];
extern unsigned char canon_page_row_event[];
extern unsigned char canon_dialog_place[];
extern unsigned char canon_dialog_list_grey[];
extern unsigned char canon_touch_state[];
extern unsigned char canon_touch_is_on[];
extern unsigned char canon_touch_fields[];
extern unsigned char canon_touch_only[];
extern unsigned char canon_touch_look[];
extern unsigned char canon_dialog_lists[];
extern unsigned char canon_dialog_list_value[];
extern unsigned char canon_dialog_item_visible[];
extern unsigned char canon_set_gui_develop_busy[];
extern unsigned char canon_get_gui_develop_busy[];
extern unsigned char canon_set_indev_busy[];
extern unsigned char canon_get_indev_busy[];
extern unsigned char canon_dialog_draw[];
extern unsigned char canon_dialog_delete[];
extern unsigned char canon_dialog_create[];
extern unsigned char canon_dialog_show[];
extern unsigned char canon_dialog_move[];
extern unsigned char canon_dialog_set[];
extern unsigned char canon_dialog_get[];
extern unsigned char canon_dialog_focus[];
extern unsigned char canon_dialog_pass_keys[];
extern unsigned char canon_display_layer_on[];
extern unsigned char canon_finder_layer_on[];
extern unsigned char canon_display_layer_off[];
extern unsigned char canon_finder_layer_off[];
extern unsigned char canon_waveform_layer_colour[];
extern unsigned char canon_waveform_layer_show[];
extern unsigned char canon_waveform_layer_opacity[];
extern unsigned char canon_fio_open[];
extern unsigned char canon_fio_create[];
extern unsigned char canon_fio_remove[];
extern unsigned char canon_fio_read[];
extern unsigned char canon_fio_read_large[];
extern unsigned char canon_fio_write[];
extern unsigned char canon_fio_write_large[];
extern unsigned char canon_fio_close[];
extern unsigned char canon_fio_get_size[];
extern unsigned char canon_fio_flush[];
extern unsigned char canon_fio_mount_check[];
extern unsigned char canon_queue_count[];
extern unsigned char canon_task_to_core[];
extern unsigned char canon_area_ask[];
extern unsigned char canon_area_return[];
extern unsigned char canon_area_address[];
extern unsigned char canon_area_size[];
extern unsigned char canon_drawing_hold[];
extern unsigned char canon_drawing_resume[];
extern unsigned char canon_drawing_unlock[];
extern unsigned char canon_drawing_lock[];
extern unsigned char canon_rsc_chunk_bytes[];
extern unsigned char canon_rsc_chunk_address[];
extern unsigned char canon_rsc_first_chunk[];
extern unsigned char canon_map_cpu_buffer[];
extern unsigned char canon_unmap_cpu_buffer[];
extern unsigned char canon_audio_state_query[];
extern unsigned char canon_sleep_ms[];
extern unsigned char canon_property_register[];
extern unsigned char canon_property_acknowledge[];
extern unsigned char canon_property_get[];
extern unsigned char canon_reader_start[];
extern unsigned char canon_reader_reset[];
extern unsigned char canon_reader_prepare[];
extern unsigned char canon_reader_nobody[];
extern unsigned char canon_reader_end_receiver_set[];
extern unsigned char canon_reader_receivers_remove[];
extern unsigned char canon_reader_control_off[];
extern unsigned char canon_reader_stop[];
extern unsigned char canon_reader_after_end[];
extern unsigned char canon_reader_address[];
extern unsigned char canon_reader_sizes[];
extern unsigned char canon_reader_mode[];
extern unsigned char canon_reader_format[];
extern unsigned char canon_dcache_invalidate[];
extern unsigned char canon_dcache_clean[];
extern unsigned char canon_cache_invalidate[];
extern unsigned char canon_semaphore_create[];
extern unsigned char canon_semaphore_take[];
extern unsigned char canon_semaphore_give[];
extern unsigned char canon_debug_message[];
extern unsigned char canon_bzero[];
extern unsigned char canon_unit_users_add[];
extern unsigned char canon_unit_users_remove[];
extern unsigned char canon_uiope_post_key[];
extern unsigned char canon_audio_beep_start[];
extern unsigned char canon_rsc_allocate[];
extern unsigned char canon_rsc_free[];
extern unsigned char canon_menu_dialog_of_page[];
extern unsigned char canon_waveform_area[];
extern unsigned char canon_waveform_levels[];
extern unsigned char canon_waveform_spot[];
extern unsigned char canon_waveform_line[];
extern unsigned char canon_fm_resize_info[];
extern unsigned char canon_gui_timer[];
extern unsigned char canon_counter_empty[];
extern unsigned char canon_waveform_start[];
extern unsigned char canon_waveform_on_done[];
extern unsigned char canon_menu_name_row[];
extern unsigned char canon_counter_receiver_set[];
extern unsigned char canon_counter_matrix[];
extern unsigned char canon_counter_interrupt[];
extern unsigned char canon_menu_row[];
extern unsigned char canon_live_reader_receiver[];
extern unsigned char canon_rec_press_caller[];
extern unsigned char canon_rec_confirmed_caller[];
extern unsigned char canon_histogram_show[];
extern unsigned char canon_reason_open[];
extern unsigned char canon_reason_make[];
extern unsigned char canon_text_certification_logo[];
extern unsigned char canon_text_manual_url[];
/* The build compiles this with -mlong-calls, because Canon's functions are far away. Ours are near. */
#pragma no_long_calls
#endif

#define CANON_MENU_ENTRY_BATTERY_INFO CANON_FIXED(0x00000071) /* number of the entry "Battery info." of the Setup menu */
#define CANON_MENU_ENTRY_CERTIFICATION_LOGO CANON_FIXED(0x0000007C) /* number of the entry "Certification Logo Display" of the Setup menu */
#define CANON_MENU_ENTRY_MANUAL_URL CANON_FIXED(0x000000B9) /* number of the entry "Manual/software URL" of the Setup menu */
#define CANON_DIALOG_MENU_PAGE CANON_NUMBER(canon_dialog_menu_page, 0x00000110) /* number of Canon's page of the menu for the zebra; the pages of R Mod take its form, two rows with a list and two without */
#define CANON_DIALOG_NUMBER_PAGE CANON_NUMBER(canon_dialog_number_page, 0x000001FF) /* number of Canon's page with a number of three digits */
#define CANON_DIALOG_LINE_PAGE CANON_NUMBER(canon_dialog_line_page, 0x00000250) /* number of Canon's page with a line of text above such digits */
#define CANON_DIALOG_COUNT CANON_NUMBER(canon_dialog_count, 0x0000026D) /* how many dialogs the table DIALOGS has */
#define CANON_PICTURE_HISTOGRAM CANON_NUMBER(canon_picture_histogram, 0x00000623) /* number of Canon's picture of a histogram in its frame */
#define CANON_PICTURE_CLOSE CANON_NUMBER(canon_picture_close, 0x00000750) /* number of Canon's X that closes the magnified view */
#define CANON_TEXT_ID_CERTIFICATION_LOGO CANON_FIXED(0x00000899) /* menu text number of "Certification Logo Display" */
#define CANON_TEXT_ID_BATTERY_INFO CANON_FIXED(0x00000947) /* menu text number of "Battery info." */
#define CANON_SETTING_MOVIE_SIZE CANON_NUMBER(canon_setting_movie_size, 0x00000F60) /* place in the object of GUI_SETTINGS: one byte, the size of a movie */
#define CANON_KERNEL_ROUTE_CPU CANON_FIXED(0x00001008) /* kernel word: the core that DebugMsg writes its line for */
#define CANON_KERNEL_INTERRUPT_DEPTH CANON_FIXED(0x0000100C) /* kernel word: not 0 while an interrupt is handled */
#define CANON_KERNEL_CURRENT_TASK CANON_FIXED(0x00001028) /* kernel word: the running task */
#define CANON_KERNEL_DISPATCH_LOCK CANON_FIXED(0x0000102C) /* kernel word: not 0 while no task may be switched */
#define CANON_SETTING_ALWAYS_BASIC CANON_NUMBER(canon_setting_always_basic, 0x00001088) /* place in the object of GUI_SETTINGS: 1 when the basic displays stand on every page of INFO */
#define CANON_TEXT_ID_MANUAL_URL CANON_FIXED(0x0000150A) /* menu text number of "Manual/software URL" */
#define CANON_PICTURE_ON_DISPLAY CANON_FIXED(0x00001C34) /* where the object of DVCTRL has the picture that the rear screen shows, 36 bytes: curve +0xC, brightest code +0x14; the viewfinder's comes next */
#define CANON_GUI_MODE_IS_PLAYBACK CANON_FIXED(0x00002002) /* value of GUI_MODE in playback */
#define CANON_GUI_MODE_IS_MENU CANON_FIXED(0x00002003) /* value of GUI_MODE in the menu */
#define CANON_SETTING_ZEBRA CANON_NUMBER(canon_setting_zebra, 0x0000216C) /* place in the object of GUI_SETTINGS: Canon's zebra, 16 bytes: on, patterns, level of Zebra 1, level of Zebra 2 */
#define CANON_MEMORY_LISTS_CRC32 CANON_NUMBER(canon_memory_lists_crc32, 0x632173EC) /* CRC-32 of Canon's five lists of memory users, 844 bytes */
#define CANON_MEMORY_WINDOW_2 CANON_FIXED(0x60000000) /* memory window 2 as the processor sees it, not cached */
#define CANON_SCOPE_MAPS CANON_FIXED(0x60060000) /* free part of a block that Canon keeps there for a program, which ends at +0x56340 of the window; the block ends at +0x100000 */
#define CANON_MICROSECOND_TIMER CANON_FIXED(0xC021000C) /* a timer that Canon keeps running for its log: counts down by one each microsecond; only read */
#define CANON_LIVE_TRIGGER_REGISTER CANON_FIXED(0xD2403330) /* value of LIVE_TRIGGER in the live view: a register that is never read here */
#define CANON_PORT_PULSE CANON_FIXED(0xD2466024) /* register: resets picture port 1 */
#define CANON_PORT_REGISTERS CANON_FIXED(0xD2466200) /* registers of picture port 1 */
#define CANON_READER_REGISTERS CANON_FIXED(0xD246A600) /* registers of memory reader 0x56 */
#define CANON_READER_COLOUR_SIGN CANON_FIXED(0xD246A8F4) /* register of memory reader 0x56: lowest two bits 0 for colours with a sign */
#define CANON_PORT_TRIGGER CANON_FIXED(0xD246B174) /* register: own trigger of picture port 1 */
#define CANON_PORT_READERS CANON_FIXED(0xD246B22C) /* registers: which memory reader feeds picture port 0, 1 and 2 */
#define CANON_ENGINE_REGISTERS CANON_FIXED(0xD2730000) /* registers that the units of the picture engine have in common: clocks, resets, triggers, sources, controls */
#define CANON_SCALER_REGISTERS CANON_FIXED(0xD2731800) /* registers of the scaler of the waveform unit */
#define CANON_COUNTER_REGISTERS CANON_FIXED(0xD2736400) /* registers of the counter of the waveform unit */
#define CANON_CUTTER_REGISTERS CANON_FIXED(0xD2737C00) /* registers of the cutter of the waveform unit */
#define CANON_WRITER_2_REGISTERS CANON_FIXED(0xD2738C00) /* registers of writer 2 of the picture engine */
#define CANON_DISPLAY_BLOCK CANON_FIXED(0xD2823000) /* bits 0 to 2 of the rear screen: 0 while it is off; the viewfinder is 0x10000 higher */
#define CANON_LEVEL_UNIT CANON_FIXED(0xD2826010) /* register of the rear screen's level unit, which paints the zebra: bit 31 is on; the viewfinder's is 0x10000 higher */
#define CANON_LEVEL_UNIT_RANGES CANON_FIXED(0xD2826020) /* its eight ranges, 16 bytes each, bit 31 of the first word is on */
#define CANON_TRANSLATION_TABLE CANON_FIXED(0xDFFC0000) /* first-level translation table of Canon's boot loader (TTBR1) */
#define CANON_TRANSLATION_TABLE_ROM CANON_FIXED(0xDFFC3800) /* its entries for 0xE0000000 and up, Canon's ROM */
#define CANON_LOADER_PEER_WORD_1 CANON_FIXED(0xDFFC4804) /* boot loader word about the second core, compared before the page tables change */
#define CANON_LOADER_PEER_WORD_2 CANON_FIXED(0xDFFC4808) /* as LOADER_PEER_WORD_1 */
#define CANON_LOADER_PEER_WORD_3 CANON_FIXED(0xDFFC4884) /* as LOADER_PEER_WORD_1 */
#define CANON_LOADER_PEER_WORD_4 CANON_FIXED(0xDFFC4888) /* as LOADER_PEER_WORD_1 */
#define CANON_SECOND_CORE_START CANON_FIXED(0xDFFC4FA0) /* boot loader word: where the second core waits for its start address */
#define CANON_CAMIF_PREPARE CANON_FIXED(0xE0005B79) /* boot loader: prepares the CamIF processor, called once at the start */
#define CANON_MAIN_START CANON_FIXED(0xE0100000) /* start of Canon's main program, also its first page */
#define CANON_INIT_TASK CANON_FIXED(0xE010021F) /* Canon's init callback, called by init_wrapper */
#define CANON_LIVE_RING_NEXT CANON_NUMBER(canon_live_ring_next, 0x0000B028) /* distance behind the start of the object that LIVE_RING points to: bits 16 to 23 are the small live picture that is filled next */
#define CANON_READER_PARTNER_OF_OURS CANON_NUMBER(canon_reader_partner_of_ours, 0x0000003A) /* the only partner that memory reader 0x56 may have in READER_PARTNERS */
#define CANON_MEMORY_AREA_LAST_REGION CANON_NUMBER(canon_memory_area_last_region, 0x000000E0) /* the highest number among the parts of Canon's work memory that share the memory of area 0x1C */
#define CANON_FAST_MODES_KNOWN CANON_NUMBER(canon_fast_modes_known, 0x384B344B) /* "8K4K" in letters: the numbers of --scopes-fast-modes are those of this firmware; the builder puts 0 there for a firmware on which one of them is not known */
#define CANON_SHUTTER_CONTEXT_COUNT CANON_NUMBER(canon_shutter_context_count, 0x00001A14) /* distance of the release counter behind the start of the object that SHUTTER_CONTEXT points to */
#define CANON_FREE_MEMORY_BYTES CANON_NUMBER(canon_free_memory_bytes, 0x00112D70) /* length of Canon's free memory */
#define CANON_FREE_MEMORY_START CANON_NUMBER(canon_free_memory_start, 0x001994A8) /* start of Canon's free memory, from which R Mod takes its part */
#define CANON_RESIDENT_BASE CANON_NUMBER(canon_resident_base, 0x001994B0) /* where R Mod's own part lies: in the free memory, not an address of Canon */
#define CANON_OBJECTS_START CANON_NUMBER(canon_objects_start, 0x002AC218) /* start of Canon's object pool, behind the free memory */
#define CANON_FIRMWARE_SUM CANON_NUMBER(canon_firmware_sum, 0x22C94093) /* sum of the first 256 KiB of Canon's main program, says which firmware runs */
#define CANON_CAMERA_SWITCHES_OFF CANON_NUMBER(canon_camera_switches_off, 0x000045A4) /* 1 from the moment on at which the camera switches itself off */
#define CANON_ERROR_NUMBER CANON_NUMBER(canon_error_number, 0x000046F4) /* Canon's error number (Err), 0 for none */
#define CANON_CAMERA_HEAT CANON_NUMBER(canon_camera_heat, 0x00004850) /* not 0 while Canon warns of heat */
#define CANON_MEMORY_CONFIG CANON_NUMBER(canon_memory_config, 0x00004F48) /* which lists of memory users are loaded, 1 in the live view */
#define CANON_MEMORY_CONFIG_LOCK CANON_NUMBER(canon_memory_config_lock, 0x00004F50) /* handle of the semaphore that whoever changes MEMORY_CONFIG holds */
#define CANON_PROPERTY_MANAGER CANON_NUMBER(canon_property_manager, 0x0000513C) /* pointer to the property manager, 0 until it is ready */
#define CANON_GUI_QUEUE CANON_NUMBER(canon_gui_queue, 0x00005474) /* GUI event queue: +0 and +8 count its clearings, +4 its length */
#define CANON_LIVE_PATH CANON_NUMBER(canon_live_path, 0x00006898) /* how the live view is open: 0 and 1 with one picture, 2 and 3 with two halves of a picture, 4 closed */
#define CANON_DIALOG_TABLE CANON_NUMBER(canon_dialog_table, 0x00006900) /* address of the table in which Canon finds its dialogs by number */
#define CANON_LIVE_READY_1 CANON_NUMBER(canon_live_ready_1, 0x00007304) /* 1 while the live view runs */
#define CANON_MEMORY_COPY_CHANNELS CANON_NUMBER(canon_memory_copy_channels, 0x00007388) /* one record of 0x20 bytes for each channel of the copy unit; +0x10 is not 0 when the channel is set up */
#define CANON_MEMORY_REGIONS_WAITING CANON_NUMBER(canon_memory_regions_waiting, 0x00007B10) /* pointer to one word for each region of the work memory: not 0 while somebody waits for it */
#define CANON_DISPLAY_DEVICE CANON_NUMBER(canon_display_device, 0x00008EDC) /* the display in use: 1 is the viewfinder */
#define CANON_GUI_DISPLAY CANON_NUMBER(canon_gui_display, 0x00008EE0) /* the display of the GUI: 0 rear screen, 1 viewfinder, higher ones on a cable */
#define CANON_GUI_MODE CANON_NUMBER(canon_gui_mode, 0x00008F40) /* what the GUI shows, for example playback */
#define CANON_PLAYBACK_IMAGES CANON_NUMBER(canon_playback_images, 0x00008F78) /* how many images playback shows, 4 and more in the index */
#define CANON_PLAYBACK_WAITS CANON_NUMBER(canon_playback_waits, 0x00009294) /* 1 while playback waits for the file of an image */
#define CANON_UIOPE_MODE CANON_NUMBER(canon_uiope_mode, 0x000092D0) /* UiOpe: which part of Canon's GUI gets a key; +4 is its key handler */
#define CANON_MOVIE_RECORDER CANON_NUMBER(canon_movie_recorder, 0x00009FB4) /* pointer to the object of the movie recorder; +0x28 leads to the one with the level of its buffer */
#define CANON_JOB_STATE_MAIN CANON_NUMBER(canon_job_state_main, 0x0000A0D4) /* state of the photo job, main bits: 0 when nothing is taken or written */
#define CANON_JOB_STATE_SUB CANON_NUMBER(canon_job_state_sub, 0x0000A0D8) /* state of the photo job, further bits */
#define CANON_LIVE_READY_2 CANON_NUMBER(canon_live_ready_2, 0x0000A2F4) /* 1 while the live view runs */
#define CANON_HISTOGRAM_COUNT CANON_NUMBER(canon_histogram_count, 0x0000AE44) /* pointer to Canon's record of its last count of the live picture: +4 points, from +8 on the addresses of four tables of 256 words: brightness, red, green, blue */
#define CANON_LIVE_FRAME_NUMBER CANON_NUMBER(canon_live_frame_number, 0x0000AF54) /* number of the live picture, one more with each */
#define CANON_DRIVE_MODE CANON_NUMBER(canon_drive_mode, 0x0000B9E8) /* the kind of movie or photo that the camera is set to; 28 and 38 are HDR movies */
#define CANON_LIVE_VIEW_PATH CANON_NUMBER(canon_live_view_path, 0x0000B9F4) /* pointer to Canon's record of the live view; from +0x18C on: where the picture is on the display */
#define CANON_HISTOGRAM_WAYS CANON_NUMBER(canon_histogram_ways, 0x0000BA68) /* pointer to Canon's three ways to its histogram, 0x118 bytes each; from +0x98 on: width in memory, width and height of the picture, width, height, x and y of the part that is counted */
#define CANON_HISTOGRAM_WAY CANON_NUMBER(canon_histogram_way, 0x0000BA70) /* number of the way in use, 0 to 2 */
#define CANON_LIVE_VIEW_MAGNIFY_1 CANON_NUMBER(canon_live_view_magnify_1, 0x0000BB6C) /* not 0 while the live picture is magnified */
#define CANON_LIVE_VIEW_MAGNIFY_2 CANON_NUMBER(canon_live_view_magnify_2, 0x0000BB70) /* as LIVE_VIEW_MAGNIFY_1 */
#define CANON_AUDIO_CONTEXT CANON_NUMBER(canon_audio_context, 0x00010230) /* pointer to the object that plays Canon's beeps */
#define CANON_AUDIOCTRL CANON_NUMBER(canon_audioctrl, 0x00010234) /* pointer to the AudioCtrl object */
#define CANON_AUDIO_IC CANON_NUMBER(canon_audio_ic, 0x00010240) /* pointer to the object of the audio chip */
#define CANON_LIVE_PARAMETERS CANON_NUMBER(canon_live_parameters, 0x000105B4) /* pointer to the parameters with which Canon opens the live view; +0x5C opens the waveform unit too */
#define CANON_DISPLAY_MASKS CANON_NUMBER(canon_display_masks, 0x00010684) /* pointer to the object whose word +0x18 says which displays are on */
#define CANON_DVCTRL CANON_NUMBER(canon_dvctrl, 0x000106A4) /* pointer to the display controller object with the pictures of LCD and viewfinder */
#define CANON_DISPLAY_OUTPUT CANON_NUMBER(canon_display_output, 0x000106D8) /* the kind of display in use: 0 rear screen, 1 viewfinder, higher ones on a cable */
#define CANON_DISPLAY_MEMORY_USE CANON_NUMBER(canon_display_memory_use, 0x000106EC) /* bit 2: 4K over HDMI is asked for */
#define CANON_LIVE_TRIGGER CANON_NUMBER(canon_live_trigger, 0x0001193C) /* address of the register that starts each picture of the live view */
#define CANON_SHUTTER_CONTEXT CANON_NUMBER(canon_shutter_context, 0x0001259C) /* pointer to the object that holds the release counter */
#define CANON_DOF_BUTTON CANON_NUMBER(canon_dof_button, 0x000128C8) /* pointer to the record with the buttons of the camera; the byte +0xE3 is 1 while the depth-of-field button is down */
#define CANON_MEMORY_LISTS_LOADED CANON_NUMBER(canon_memory_lists_loaded, 0x00013850) /* its first byte is 1 while Canon's lists of memory users are loaded */
#define CANON_MEMORY_RIGHTS_COPY_1 CANON_NUMBER(canon_memory_rights_copy_1, 0x000138E0) /* its third byte is 1 while the copy engine may use memory window 1 */
#define CANON_WAVEFORM_MEMORY_RIGHT CANON_NUMBER(canon_waveform_memory_right, 0x00013A04) /* its second byte is 1 while the waveform unit may write into memory window 2 */
#define CANON_FINDER_MEMORY_RIGHT CANON_NUMBER(canon_finder_memory_right, 0x00013A60) /* its highest byte is 1 while the layers of the viewfinder may read memory window 2 */
#define CANON_REAR_MEMORY_RIGHT CANON_NUMBER(canon_rear_memory_right, 0x00013A64) /* its second byte is 1 while those of the rear screen may */
#define CANON_MEMORY_RIGHTS_WRITER_2 CANON_NUMBER(canon_memory_rights_writer_2, 0x00013B70) /* its second byte is 1 while writer 2 of the picture engine may use memory window 3 */
#define CANON_MEMORY_RIGHTS_COPY CANON_NUMBER(canon_memory_rights_copy, 0x00013BC0) /* its first byte is 1 while the copy engine may use memory window 3 */
#define CANON_MEMORY_RIGHTS_LIVE CANON_NUMBER(canon_memory_rights_live, 0x00013C78) /* its third byte is 1 while the reader of the live view may use memory window 3 */
#define CANON_MEMORY_RIGHTS_READER CANON_NUMBER(canon_memory_rights_reader, 0x00013C7C) /* its second byte is 1 while memory reader 0x56 may use memory window 3 */
#define CANON_LOGGED_WORD_158D0 CANON_NUMBER(canon_logged_word_158d0, 0x000158D0) /* only written to the log at the start; meaning not known */
#define CANON_LIVE_VIEW_DIALOG CANON_NUMBER(canon_live_view_dialog, 0x00016AD4) /* Canon's dialog of the live view, 0 while there is none */
#define CANON_LIVE_VIEW_OVER CANON_NUMBER(canon_live_view_over, 0x00016AE4) /* what stands over the live picture: 3 Quick Control, 61 a message */
#define CANON_LIVE_DIALOGS_SHOWN CANON_NUMBER(canon_live_dialogs_shown, 0x00016AE8) /* 1 while the dialogs of the live view are on the screen, 0 under a menu */
#define CANON_RECORDING_STATE CANON_NUMBER(canon_recording_state, 0x00016DD4) /* movie recording: 0 idle, 1 button pressed, 3 recording */
#define CANON_GUI_SETTINGS CANON_NUMBER(canon_gui_settings, 0x000171DC) /* pointer to the object with the GUI's copy of the settings, +0x18C0 is the aspect ratio */
#define CANON_MENU_COLOURS CANON_NUMBER(canon_menu_colours, 0x000173DC) /* number of the function of the menu whose group of colours the pages take */
#define CANON_GUI_DEVELOP_STATE CANON_NUMBER(canon_gui_develop_state, 0x00017454) /* state of a development started in the GUI, 0 when idle */
#define CANON_PLAYBACK_VIEW CANON_NUMBER(canon_playback_view, 0x00017674) /* the kind of view of playback: 1 is one image */
#define CANON_PLAYBACK_DIALOG CANON_NUMBER(canon_playback_dialog, 0x00017680) /* the dialog over the image in playback, 0 for none */
#define CANON_PLAYBACK_ENLARGED CANON_NUMBER(canon_playback_enlarged, 0x00017684) /* 0 while the image in playback is not enlarged */
#define CANON_PLAYBACK_PLAYER CANON_NUMBER(canon_playback_player, 0x00017B70) /* pointer to the player for clips: +0x1C is 0 without a clip, 1 while it stands, higher while it moves */
#define CANON_LIVE_READY_3 CANON_NUMBER(canon_live_ready_3, 0x00017D5C) /* 2 while the live view runs */
#define CANON_LIVE_RING CANON_NUMBER(canon_live_ring, 0x00018144) /* pointer to the record with the ring of small live pictures: +0xB028 which one comes next, +0x40 four records of 0xA0 bytes */
#define CANON_AUDIO_OUTPUT CANON_NUMBER(canon_audio_output, 0x00019140) /* pointer to the object of the audio output */
#define CANON_AUDIO_ICU_CACHE CANON_NUMBER(canon_audio_icu_cache, 0x00019158) /* which parameter table the audio output uses (+0) and whether it is set (+4) */
#define CANON_LIVE_ENTRY CANON_NUMBER(canon_live_entry, 0x00019834) /* pointer to the entry of the live view, whose word +8 is 2 while it runs */
#define CANON_LIVE_FRAME_AT_WORK CANON_NUMBER(canon_live_frame_at_work, 0x00019858) /* not 0 while a picture of the live view is at work */
#define CANON_GUI_TIMERS CANON_NUMBER(canon_gui_timers, 0x000198C8) /* handle of the queue with Canon's free timers for the GUI */
#define CANON_DIALOG_TAG CANON_NUMBER(canon_dialog_tag, 0x000198F4) /* the word with which each living dialog begins */
#define CANON_GUI_COLOURS_READY CANON_NUMBER(canon_gui_colours_ready, 0x0001996C) /* 1 while the table of GUI_COLOURS is there */
#define CANON_GUI_COLOURS CANON_NUMBER(canon_gui_colours, 0x0001997C) /* pointer to the GUI's 512 colours: opacity, red, green, blue */
#define CANON_VMIX_STATE CANON_NUMBER(canon_vmix_state, 0x000199C8) /* state of the video mixer */
#define CANON_HIGHLIGHT_ALERT CANON_NUMBER(canon_highlight_alert, 0x00019B6C) /* 1 while playback lets blown highlights blink */
#define CANON_LIVE_UNITS CANON_NUMBER(canon_live_units, 0x0001E704) /* units of the live view: +0 place in the ring of pictures, +8 those that are open, +0x58 those that Canon waits for */
#define CANON_LIVE_PICTURE_KIND CANON_NUMBER(canon_live_picture_kind, 0x0001E728) /* 0x76 while the live view runs as a movie needs it */
#define CANON_LIVE_PORT_USE CANON_NUMBER(canon_live_port_use, 0x0001E7EC) /* how the ports from the memory readers to the picture engine are used */
#define CANON_LIVE_VIEW_STATE CANON_NUMBER(canon_live_view_state, 0x0002031C) /* pointer to the state of the live view: word +0x9EC is 3 in standby and 4 in a clip */
#define CANON_DRAW_FRAME_REQUEST CANON_NUMBER(canon_draw_frame_request, 0x00020588) /* 1 asks the task DrawFrame to draw the layer of the AF frames again */
#define CANON_DRAW_FRAME_SHOWN CANON_NUMBER(canon_draw_frame_shown, 0x0002058C) /* 1 while that layer is shown */
#define CANON_DRAW_FRAME_LAST CANON_NUMBER(canon_draw_frame_last, 0x000205B4) /* place in DRAW_FRAME_OBJECTS of the last of Canon's eight objects; 7 until Canon has made them */
#define CANON_DRAW_FRAME_CANVAS CANON_NUMBER(canon_draw_frame_canvas, 0x000205F0) /* width and height of the display that the layer is for */
#define CANON_LIVE_VIEW_MAGNIFICATION CANON_NUMBER(canon_live_view_magnification, 0x00022188) /* 1 while the live picture is not magnified */
#define CANON_HISTOGRAM_DIALOG CANON_NUMBER(canon_histogram_dialog, 0x0002223C) /* Canon's dialog with the histogram of the live view, 0 while there is none */
#define CANON_INFO_PAGE CANON_NUMBER(canon_info_page, 0x000229F4) /* which page of displays INFO has chosen in the live view */
#define CANON_REASON_PAGE CANON_NUMBER(canon_reason_page, 0x00023A78) /* the page of Canon's screen that says why something cannot be used, odd or 0: it did not open */
#define CANON_MENU_PAGE_STARTED CANON_NUMBER(canon_menu_page_started, 0x00023B28) /* the page of the menu on which an entry was started last */
#define CANON_PLAYBACK_CLIP_OPEN CANON_NUMBER(canon_playback_clip_open, 0x0002482C) /* 1 while playback has a clip open */
#define CANON_AUDIO_AK_PARAMETERS CANON_NUMBER(canon_audio_ak_parameters, 0x00028C78) /* pointer to the parameter table of the AK chip */
#define CANON_AUDIO_VAIF_PARAMETERS CANON_NUMBER(canon_audio_vaif_parameters, 0x00028C84) /* pointer to the parameter table of the VAIF output */
#define CANON_WRITER_2_RECEIVERS CANON_NUMBER(canon_writer_2_receivers, 0x0002FC18) /* who is told of the seven events of writer 2, one word each: 1 the end, 6 the answer to a stop */
#define CANON_WAVEFORM_RECEIVER CANON_NUMBER(canon_waveform_receiver, 0x0002FCE8) /* who is told when the waveform unit has written a map, 0 for nobody */
#define CANON_WAVEFORM_INPUT CANON_NUMBER(canon_waveform_input, 0x00030630) /* not 0 while pictures go into the waveform unit */
#define CANON_LOGGED_WORD_30830 CANON_NUMBER(canon_logged_word_30830, 0x00030830) /* only written to the log at the start; meaning not known */
#define CANON_LOGGED_WORD_30840 CANON_NUMBER(canon_logged_word_30840, 0x00030840) /* only written to the log at the start; meaning not known */
#define CANON_LIVE_READER_STATE CANON_NUMBER(canon_live_reader_state, 0x00039F64) /* the live view's reader: +0 its owner, +4 bit 0 is 1 while it runs */
#define CANON_LIVE_READER_ENDS CANON_NUMBER(canon_live_reader_ends, 0x0003A148) /* not 0 while the live view's reader comes to its end */
#define CANON_COUNTER_RECEIVER CANON_NUMBER(canon_counter_receiver, 0x0003A814) /* who is told when the counter of the waveform unit is empty */
#define CANON_COLOUR_JOB CANON_NUMBER(canon_colour_job, 0x00041B40) /* two words, not 0 while Canon's colour job uses writer 2 */
#define CANON_INTERRUPT_HANDLERS CANON_NUMBER(canon_interrupt_handlers, 0x000FDF58) /* handler and argument of each interrupt, 8 bytes each; +0x1600 the cores that take it, two bits each */
#define CANON_MEMORY_REGIONS_USED CANON_NUMBER(canon_memory_regions_used, 0x0010C550) /* a bit for each region of the work memory that is in use */
#define CANON_DISPLAY_MEMORIES CANON_NUMBER(canon_display_memories, 0x0012CDF0) /* pointers to the managers of picture memory of rear screen and viewfinder: +0x68 the address, low and high word, of the picture that is shown */
#define CANON_PLAYBACK_INFO_PAGE CANON_NUMBER(canon_playback_info_page, 0x0013F1C0) /* which page of displays INFO has chosen in playback: 2 is the one with the histogram */
#define CANON_PLAYBACK_IMAGE CANON_NUMBER(canon_playback_image, 0x0013F1D0) /* handle of the image that playback shows */
#define CANON_PLAYBACK_BLOCK CANON_NUMBER(canon_playback_block, 0x0014062C) /* width and height of the block of memory into which playback draws an image */
#define CANON_PLAYBACK_DRAWN CANON_NUMBER(canon_playback_drawn, 0x0014081C) /* x, y, width and height of the image in that block, without the black sides */
#define CANON_RENDERER_SLOTS CANON_NUMBER(canon_renderer_slots, 0x00150AA8) /* pictures of the GUI renderer, 6 records of 12 bytes */
#define CANON_VMIX_OUTPUTS CANON_NUMBER(canon_vmix_outputs, 0x00150B80) /* outputs of the video mixer, 4 records of 52 bytes */
#define CANON_READER_PARTNERS CANON_NUMBER(canon_reader_partners, 0x00153690) /* the partner of each memory reader, one word each */
#define CANON_READER_HOLD CANON_NUMBER(canon_reader_hold, 0x001539C0) /* not 0 while memory reader 0x56 is being stopped */
#define CANON_READER_END_RECEIVERS CANON_NUMBER(canon_reader_end_receivers, 0x00153DF0) /* who is told of the end of each memory reader: function and argument */
#define CANON_READER_STOP_RECEIVER CANON_NUMBER(canon_reader_stop_receiver, 0x00154450) /* who is told that memory reader 0x56 has stopped: function and argument */
#define CANON_LIVE_PICTURE_SIZE CANON_NUMBER(canon_live_picture_size, 0x00154BE4) /* size of the live picture in strips: four words for its width, four for its height */
#define CANON_INFO_PAGES CANON_NUMBER(canon_info_pages, 0x00173690) /* the pages of displays: for each one 1 when it is in use, and a word with its displays */
#define CANON_UNIT_USERS CANON_NUMBER(canon_unit_users, 0x00182D20) /* how many users each unit of the camera has, one word each */
#define CANON_DRAW_FRAME_OBJECTS CANON_NUMBER(canon_draw_frame_objects, 0x001863B0) /* the ten objects that DrawFrame draws, 12 bytes each: kind, address, visible */
#define CANON_HOOK_ROOT_PEER CANON_NUMBER(canon_hook_root_peer, 0xE0100C54) /* hook root_peer_shim: the second core is checked before Canon goes on */
#define CANON_HOOK_LOG_COPY CANON_NUMBER(canon_hook_log_copy, 0xE02A73E6) /* hook export_refresh_precopy: right before Canon copies its log */
#define CANON_HOOK_DRAW_FRAME CANON_NUMBER(canon_hook_draw_frame, 0xE0493116) /* hook markers_draw_entry: DrawFrame, before it clears the layer and draws its objects */
#define CANON_HOOK_GUI_EVENT CANON_NUMBER(canon_hook_gui_event, 0xE04A8028) /* hook combo_gui_dispatch_entry and quick_touch_entry: Canon's function for GUI events of class 0 */
#define CANON_HOOK_DEVELOP_END CANON_NUMBER(canon_hook_develop_end, 0xE0549258) /* hook inject_develop_end_entry: INDEV_DevelopEnd */
#define CANON_HOOK_RECORDING_STATE CANON_NUMBER(canon_hook_recording_state, 0xE07C6FBC) /* hook rec_state_entry: GUI_SetRecordingState */
#define CANON_MEMCPY CANON_NUMBER(canon_memcpy, 0xE080A04C) /* copies memory; ARM code, so without the Thumb bit */
#define CANON_HOOK_MEMORY_LISTS CANON_NUMBER(canon_hook_memory_lists, 0xE08DEE70) /* one word: the address of Canon's lists of memory users, which scopes_lists replaces */
#define CANON_HOOK_LISTS_LOAD CANON_NUMBER(canon_hook_lists_load, 0xE08DED30) /* hook scopes_lists_load_entry: Canon has chosen its lists of memory users, and gives them to the hardware next */
#define CANON_HOOK_WAVEFORM_OPEN CANON_NUMBER(canon_hook_waveform_open, 0xE09B6258) /* hook scopes_open_entry: Canon prepares the live view, right before it leaves the waveform unit closed */
#define CANON_HOOK_MENU_START CANON_NUMBER(canon_hook_menu_start, 0xE0A31578) /* hook video_menu_start_entry: Canon's function that looks up what an entry of the menu starts */
#define CANON_HOOK_MENU_TEXT CANON_NUMBER(canon_hook_menu_text, 0xE0B5D22C) /* hook q_label_entry, shutter_label_entry and video_menu_text_entry: Canon's function that returns a menu text */
#define CANON_HOOK_JPEG_ENCODE CANON_NUMBER(canon_hook_jpeg_encode, 0xE0CCB284) /* hook inject_encode_entry: the hardware JPEG encoder starts */
#define CANON_DIALOGS CANON_NUMBER(canon_dialogs, 0xE0E37BCC) /* Canon's own table of dialogs: how many, then the way from the table to each */
#define CANON_MOVIE_UNITS CANON_NUMBER(canon_movie_units, 0xE172EA38) /* Canon's list of the units of the picture engine that a movie path needs */
#define CANON_MENU_STARTS CANON_NUMBER(canon_menu_starts, 0xE1CFD018) /* Canon's table of what the entries of its menu start, 182 records of five words */
#define CANON_CAMIF_CHECK_READY CANON_NUMBER(canon_camif_check_ready, 0xE000D077) /* boot loader: 0 when the CamIF processor is ready, 1 while it is busy */
#define CANON_HOOK_ROOT_PEER_CALL_1 CANON_NUMBER(canon_hook_root_peer_call_1, 0xE0168BC9) /* first function that Canon calls at HOOK_ROOT_PEER */
#define CANON_LEVEL_UNIT_SET_RANGE CANON_NUMBER(canon_level_unit_set_range, 0xE01F4A2B) /* levels of a range (display, range, mode, direction, c, width, from, to) */
#define CANON_LEVEL_UNIT_RANGE_ON CANON_NUMBER(canon_level_unit_range_on, 0xE01F4AC3) /* a range on or off (display, range, on) */
#define CANON_LEVEL_UNIT_SET_COLOUR CANON_NUMBER(canon_level_unit_set_colour, 0xE01F4B13) /* colour of a range (display, range, Y, Cb, Cr) */
#define CANON_INIT_FACTORY CANON_NUMBER(canon_init_factory, 0xE027DC79) /* starts Canon's init task, called by create_wrapper */
#define CANON_LOG_COPY_CALLER CANON_NUMBER(canon_log_copy_caller, 0xE02A5915) /* return address of the one caller for which the log report is renewed */
#define CANON_MEMORY_COPY CANON_NUMBER(canon_memory_copy, 0xE03BED35) /* copies in memory by the copy unit and waits for it: place to, place from, both as low and high word, bytes, channel, mode; 0 good. A high word outside 1 to 5 stops the camera */
#define CANON_HOOK_ROOT_PEER_CALL_2 CANON_NUMBER(canon_hook_root_peer_call_2, 0xE03DADEB) /* second function that Canon calls at HOOK_ROOT_PEER */
#define CANON_MEMORY_COPY_CHANNEL CANON_NUMBER(canon_memory_copy_channel, 0xE03E2271) /* which channel of the copy unit is for this use; 5: copies in memory */
#define CANON_TASK_CREATE CANON_NUMBER(canon_task_create, 0xE047E975) /* RawCreateCore: makes a task */
#define CANON_TASK_DELETE CANON_NUMBER(canon_task_delete, 0xE047E9F9) /* delete_task_core: removes a task that was not started */
#define CANON_TASK_START CANON_NUMBER(canon_task_start, 0xE047EA9F) /* start_task_core: starts a task that was made */
#define CANON_DRAW_FRAME_CLEAR CANON_NUMBER(canon_draw_frame_clear, 0xE04A1995) /* clears the layer of the AF frames */
#define CANON_FRAME_OBJECT_MAKE CANON_NUMBER(canon_frame_object_make, 0xE04A2173) /* makes an object for the layer of the AF frames (kind); returns its place in DRAW_FRAME_OBJECTS, or 7 */
#define CANON_FRAME_OBJECT_SET CANON_NUMBER(canon_frame_object_set, 0xE04A2499) /* sets one property of such an object (place, property, value) */
#define CANON_FRAME_OBJECT_SHOW CANON_NUMBER(canon_frame_object_show, 0xE04A279B) /* shows (1) or hides (0) such an object (place, visible) */
#define CANON_GUI_POST_EVENT CANON_NUMBER(canon_gui_post_event, 0xE04A787B) /* posts a GUI event (class, code, arg2, arg3) */
#define CANON_TO_UNCACHED CANON_NUMBER(canon_to_uncached, 0xE04E1FE1) /* the address of the same memory outside the cache */
#define CANON_INDEV_DEVELOP_START CANON_NUMBER(canon_indev_develop_start, 0xE0548F8B) /* INDEV_DevelopStart(handle, block, startCBR, doneCBR, flag) */
#define CANON_PAGE_TITLE_DIALOG CANON_NUMBER(canon_page_title_dialog, 0xE06A08D9) /* the window with the title of a page, 0: the page is gone (page) */
#define CANON_WRITER_RECEIVER_SET CANON_NUMBER(canon_writer_receiver_set, 0xE06F44FB) /* names who is told of an event of a writer (writer, bit of the event, function, argument) */
#define CANON_WRITER_RECEIVER_REMOVE CANON_NUMBER(canon_writer_receiver_remove, 0xE06F45DD) /* nobody is told of these events any more (writer, bits of the events) */
#define CANON_WRITER_INTERRUPT CANON_NUMBER(canon_writer_interrupt, 0xE06F5FED) /* Canon's handler for the events of writer 2 */
#define CANON_WAVEFORM_INTERRUPT CANON_NUMBER(canon_waveform_interrupt, 0xE06F6035) /* Canon's handler of the interrupt "a map is written" */
#define CANON_GUI_RELEASE_FILE CANON_NUMBER(canon_gui_release_file, 0xE07104F5) /* gives back the file of a development started in the GUI */
#define CANON_PAGE_FOCUS CANON_NUMBER(canon_page_focus, 0xE0748289) /* puts the focus of a page on an item (page, item) */
#define CANON_PAGE_REMOVE CANON_NUMBER(canon_page_remove, 0xE07484F5) /* removes a page of the menu (page) */
#define CANON_PAGE_MAKE CANON_NUMBER(canon_page_make, 0xE07486F3) /* makes a page of the menu (number of its description, event function, end function): odd or 0 means error */
#define CANON_PAGE_FRAMES CANON_NUMBER(canon_page_frames, 0xE074894F) /* names the frames that follow the focus of a page (page, records, count) */
#define CANON_PAGE_TOUCH CANON_NUMBER(canon_page_touch, 0xE0748965) /* gives a page its state for touch and the function that hears a pressed row */
#define CANON_PAGE_ROWS CANON_NUMBER(canon_page_rows, 0xE07489DB) /* the rows of a page that the focus goes through (page, items, count, 0) */
#define CANON_PAGE_TOUCH_FIELDS CANON_NUMBER(canon_page_touch_fields, 0xE0748A7F) /* the fields of a page that can be touched (page, fields, count) */
#define CANON_PAGE_TITLE CANON_NUMBER(canon_page_title, 0xE0748AF3) /* title and colours of a page (page, number of a text) */
#define CANON_PAGE_MENU_FIELD CANON_NUMBER(canon_page_menu_field, 0xE0748E99) /* gives a page the field "MENU" (page, 0) */
#define CANON_PAGE_SHOW CANON_NUMBER(canon_page_show, 0xE0748FD5) /* shows a page of the menu (page) */
#define CANON_PAGE_DIALOG CANON_NUMBER(canon_page_dialog, 0xE0749023) /* the dialog of a page, 0: the page is gone (page) */
#define CANON_PAGE_LIST_OPENS CANON_NUMBER(canon_page_list_opens, 0xE0749067) /* a list opens on a page: hides its field "MENU" (page) */
#define CANON_PAGE_LIST_CLOSES CANON_NUMBER(canon_page_list_closes, 0xE074907B) /* the list has closed: shows the field again (page) */
#define CANON_PAGE_ROW_EVENT CANON_NUMBER(canon_page_row_event, 0xE0749213) /* does what an event of a row asks for (page, item, a, b) */
#define CANON_DIALOG_PLACE CANON_NUMBER(canon_dialog_place, 0xE07923DD) /* puts a dialog on a display (dialog, display) */
#define CANON_DIALOG_LIST_GREY CANON_NUMBER(canon_dialog_list_grey, 0xE07B7C19) /* a row is grey or not, and how many values its list has (dialog, item, values, 1: grey) */
#define CANON_TOUCH_STATE CANON_NUMBER(canon_touch_state, 0xE07BDBD9) /* prepares fields of a dialog for a finger that are no rows (dialog, kind, 24 bytes, 24, fields, count) */
#define CANON_TOUCH_IS_ON CANON_NUMBER(canon_touch_is_on, 0xE07BDECD) /* 1: touch is switched on in the camera */
#define CANON_TOUCH_FIELDS CANON_NUMBER(canon_touch_fields, 0xE07C1BAD) /* adds fields of a dialog that can be touched to those that it has (dialog, fields, count) */
#define CANON_TOUCH_ONLY CANON_NUMBER(canon_touch_only, 0xE07C1CB3) /* which items are seen only while touch is on (dialog, items, count) */
#define CANON_TOUCH_LOOK CANON_NUMBER(canon_touch_look, 0xE07C1F69) /* the patch behind an arrow looks pressed (0) or free (1) (dialog, item, look) */
#define CANON_DIALOG_LISTS CANON_NUMBER(canon_dialog_lists, 0xE07C2F8B) /* names the functions that hear when a list opens and closes */
#define CANON_DIALOG_LIST_VALUE CANON_NUMBER(canon_dialog_list_value, 0xE07C338D) /* the value in use of a row with a list (dialog, item, value) */
#define CANON_DIALOG_ITEM_VISIBLE CANON_NUMBER(canon_dialog_item_visible, 0xE07C33D7) /* shows or hides an item (dialog, item, 1 or 0) */
#define CANON_SET_GUI_DEVELOP_BUSY CANON_NUMBER(canon_set_gui_develop_busy, 0xE07C5F53) /* guiSetInnerDevelopBusy(value) */
#define CANON_GET_GUI_DEVELOP_BUSY CANON_NUMBER(canon_get_gui_develop_busy, 0xE07C5F79) /* reads what SET_GUI_DEVELOP_BUSY has set */
#define CANON_SET_INDEV_BUSY CANON_NUMBER(canon_set_indev_busy, 0xE07C5F7F) /* SetINDEVBusyOnDevelop(value) */
#define CANON_GET_INDEV_BUSY CANON_NUMBER(canon_get_indev_busy, 0xE07C5F95) /* reads what SET_INDEV_BUSY has set */
#define CANON_DIALOG_DRAW CANON_NUMBER(canon_dialog_draw, 0xE07C8329) /* draws what has changed in a dialog */
#define CANON_DIALOG_DELETE CANON_NUMBER(canon_dialog_delete, 0xE07C8BB1) /* deletes a dialog */
#define CANON_DIALOG_CREATE CANON_NUMBER(canon_dialog_create, 0xE07C9911) /* makes a dialog (0, 0, handler, number, context): odd means error */
#define CANON_DIALOG_SHOW CANON_NUMBER(canon_dialog_show, 0xE07C993D) /* shows a dialog */
#define CANON_DIALOG_MOVE CANON_NUMBER(canon_dialog_move, 0xE07CA133) /* moves an item (dialog, x, y, item) */
#define CANON_DIALOG_SET CANON_NUMBER(canon_dialog_set, 0xE07CA42D) /* sets a property of an item (dialog, property, value, bytes, item) */
#define CANON_DIALOG_GET CANON_NUMBER(canon_dialog_get, 0xE07CA473) /* reads a property of an item (dialog, property, value, bytes, item) */
#define CANON_DIALOG_FOCUS CANON_NUMBER(canon_dialog_focus, 0xE07CA8B7) /* the item with the focus (dialog, item) */
#define CANON_DIALOG_PASS_KEYS CANON_NUMBER(canon_dialog_pass_keys, 0xE07CACE1) /* with 0: a dialog passes on the keys that its handler does not take (dialog, 0) */
#define CANON_DISPLAY_LAYER_ON CANON_NUMBER(canon_display_layer_on, 0xE07DFD47) /* rear screen: one who hides layers hides them no more (who, layers, 0, 0) */
#define CANON_FINDER_LAYER_ON CANON_NUMBER(canon_finder_layer_on, 0xE07DFD99) /* viewfinder: as DISPLAY_LAYER_ON */
#define CANON_DISPLAY_LAYER_OFF CANON_NUMBER(canon_display_layer_off, 0xE07E0129) /* rear screen: one more hides these layers (who, layers, 0, 0) */
#define CANON_FINDER_LAYER_OFF CANON_NUMBER(canon_finder_layer_off, 0xE07E017F) /* viewfinder: as DISPLAY_LAYER_OFF */
#define CANON_WAVEFORM_LAYER_COLOUR CANON_NUMBER(canon_waveform_layer_colour, 0xE07E11EF) /* the colours of the layer with the diagram */
#define CANON_WAVEFORM_LAYER_SHOW CANON_NUMBER(canon_waveform_layer_show, 0xE07E11F3) /* the next map for that layer, and its place on the screen */
#define CANON_WAVEFORM_LAYER_OPACITY CANON_NUMBER(canon_waveform_layer_opacity, 0xE07E120B) /* how much that layer hides (display, 0 to 255) */
#define CANON_FIO_OPEN CANON_NUMBER(canon_fio_open, 0xE07E1E4B) /* FIO_OpenFile(path, 0): file, or -1 */
#define CANON_FIO_CREATE CANON_NUMBER(canon_fio_create, 0xE07E1F0B) /* FIO_CreateFile(path): file, or -1 */
#define CANON_FIO_REMOVE CANON_NUMBER(canon_fio_remove, 0xE07E207D) /* FIO_RemoveFile(path) */
#define CANON_FIO_READ CANON_NUMBER(canon_fio_read, 0xE07E2111) /* FIO_ReadFile(file, buffer, bytes) */
#define CANON_FIO_READ_LARGE CANON_NUMBER(canon_fio_read_large, 0xE07E2429) /* reads into memory given by a 64-bit bus address (file, unused, low, high, bytes) */
#define CANON_FIO_WRITE CANON_NUMBER(canon_fio_write, 0xE07E25F9) /* FIO_WriteFile(file, buffer, bytes), buffer outside the cache */
#define CANON_FIO_WRITE_LARGE CANON_NUMBER(canon_fio_write_large, 0xE07E283F) /* writes from memory given by a 64-bit bus address (file, unused, low, high, bytes) */
#define CANON_FIO_CLOSE CANON_NUMBER(canon_fio_close, 0xE07E2D6F) /* FIO_CloseFile(file) */
#define CANON_FIO_GET_SIZE CANON_NUMBER(canon_fio_get_size, 0xE07E2F87) /* size of a file as a 64-bit number (path, size): 0, or -1 */
#define CANON_FIO_FLUSH CANON_NUMBER(canon_fio_flush, 0xE07E40EF) /* writes everything to the card ("B:/") */
#define CANON_FIO_MOUNT_CHECK CANON_NUMBER(canon_fio_mount_check, 0xE07E4861) /* 1 when the card ("B:/") can be used */
#define CANON_QUEUE_COUNT CANON_NUMBER(canon_queue_count, 0xE07E6D65) /* how many messages are in a queue (queue, address of the number): 0 good */
#define CANON_TASK_TO_CORE CANON_NUMBER(canon_task_to_core, 0xE07E730F) /* SetCurrentTaskBound: binds the task that calls it to a core (0 or 1); only from a task with the interrupts on */
#define CANON_AREA_ASK CANON_NUMBER(canon_area_ask, 0xE07E796B) /* asks for a part of the work memory (number, function(argument, handle), argument) */
#define CANON_AREA_RETURN CANON_NUMBER(canon_area_return, 0xE07E79C9) /* gives such a part back (handle, function(argument), argument) */
#define CANON_AREA_ADDRESS CANON_NUMBER(canon_area_address, 0xE07E7A61) /* 64-bit bus address of such a part (handle, 0, bytes) */
#define CANON_AREA_SIZE CANON_NUMBER(canon_area_size, 0xE07E7A69) /* bytes of such a part (handle, 0) */
#define CANON_DRAWING_HOLD CANON_NUMBER(canon_drawing_hold, 0xE07E8BD5) /* Canon's window system draws nothing from now on */
#define CANON_DRAWING_RESUME CANON_NUMBER(canon_drawing_resume, 0xE07E8BDD) /* draws all that has changed since DRAWING_HOLD */
#define CANON_DRAWING_UNLOCK CANON_NUMBER(canon_drawing_unlock, 0xE07E8BEF) /* ends DRAWING_LOCK */
#define CANON_DRAWING_LOCK CANON_NUMBER(canon_drawing_lock, 0xE07E8BF7) /* nobody changes DRAWING_HOLD until DRAWING_UNLOCK */
#define CANON_RSC_CHUNK_BYTES CANON_NUMBER(canon_rsc_chunk_bytes, 0xE07EA32F) /* GetSizeOfMemoryChunk(chunk) */
#define CANON_RSC_CHUNK_ADDRESS CANON_NUMBER(canon_rsc_chunk_address, 0xE07EA36B) /* GetMemoryAddressOfMemoryChunk(chunk) */
#define CANON_RSC_FIRST_CHUNK CANON_NUMBER(canon_rsc_first_chunk, 0xE07EA5C9) /* GetFirstChunkFromSuite(suite) */
#define CANON_MAP_CPU_BUFFER CANON_NUMBER(canon_map_cpu_buffer, 0xE07F068B) /* bus address of a buffer, for FIO_READ_LARGE and FIO_WRITE_LARGE */
#define CANON_UNMAP_CPU_BUFFER CANON_NUMBER(canon_unmap_cpu_buffer, 0xE07F0719) /* ends MAP_CPU_BUFFER */
#define CANON_AUDIO_STATE_QUERY CANON_NUMBER(canon_audio_state_query, 0xE07F14DB) /* state of an audio object: 1 ready, -1 wrong handle */
#define CANON_SLEEP_MS CANON_NUMBER(canon_sleep_ms, 0xE07F1703) /* sleeps for a number of milliseconds */
#define CANON_PROPERTY_REGISTER CANON_NUMBER(canon_property_register, 0xE07F1FCB) /* asks for a call at each change of some properties */
#define CANON_PROPERTY_ACKNOWLEDGE CANON_NUMBER(canon_property_acknowledge, 0xE07F2575) /* answers such a call (token, property) */
#define CANON_PROPERTY_GET CANON_NUMBER(canon_property_get, 0xE07F265F) /* reads a property (number, address of the pointer, address of the length) */
#define CANON_READER_START CANON_NUMBER(canon_reader_start, 0xE07F2B9F) /* starts a memory reader (reader) */
#define CANON_READER_RESET CANON_NUMBER(canon_reader_reset, 0xE07F2D57) /* resets a memory reader (reader) */
#define CANON_READER_PREPARE CANON_NUMBER(canon_reader_prepare, 0xE07F3019) /* takes a memory reader into use (reader) */
#define CANON_READER_NOBODY CANON_NUMBER(canon_reader_nobody, 0xE07F3055) /* Canon's receiver for a memory reader that nobody uses */
#define CANON_READER_END_RECEIVER_SET CANON_NUMBER(canon_reader_end_receiver_set, 0xE07F33AB) /* names who is told of the end of a memory reader (reader, function, argument) */
#define CANON_READER_RECEIVERS_REMOVE CANON_NUMBER(canon_reader_receivers_remove, 0xE07F358F) /* nobody is told of the end of a memory reader any more (reader) */
#define CANON_READER_CONTROL_OFF CANON_NUMBER(canon_reader_control_off, 0xE07F379B) /* switches the control of a memory reader off (reader) */
#define CANON_READER_STOP CANON_NUMBER(canon_reader_stop, 0xE07F3CEB) /* stops a memory reader that is at work (reader, function, argument) */
#define CANON_READER_AFTER_END CANON_NUMBER(canon_reader_after_end, 0xE07F4011) /* what a memory reader needs after its end (reader) */
#define CANON_READER_ADDRESS CANON_NUMBER(canon_reader_address, 0xE07F40AB) /* where a memory reader begins (reader, 0, low half of the address, memory window) */
#define CANON_READER_SIZES CANON_NUMBER(canon_reader_sizes, 0xE07F47F7) /* what a memory reader reads (reader, format, columns, twelve words) */
#define CANON_READER_MODE CANON_NUMBER(canon_reader_mode, 0xE07F49FF) /* how a memory reader reads (reader, 0) */
#define CANON_READER_FORMAT CANON_NUMBER(canon_reader_format, 0xE07F4D95) /* format of a memory reader's picture (reader, format, 0: colours with a sign) */
#define CANON_DCACHE_INVALIDATE CANON_NUMBER(canon_dcache_invalidate, 0xE0808DD9) /* gives up a range of the data cache (start, bytes) */
#define CANON_DCACHE_CLEAN CANON_NUMBER(canon_dcache_clean, 0xE0808E41) /* writes a range of the data cache back */
#define CANON_CACHE_INVALIDATE CANON_NUMBER(canon_cache_invalidate, 0xE0808F15) /* gives up a range of the instruction and data cache */
#define CANON_SEMAPHORE_CREATE CANON_NUMBER(canon_semaphore_create, 0xE0809E39) /* CreateBinarySemaphore(name, initial) */
#define CANON_SEMAPHORE_TAKE CANON_NUMBER(canon_semaphore_take, 0xE0809F35) /* TakeSemaphore(semaphore, timeout): 0 taken */
#define CANON_SEMAPHORE_GIVE CANON_NUMBER(canon_semaphore_give, 0xE0809FAF) /* GiveSemaphore(semaphore) */
#define CANON_DEBUG_MESSAGE CANON_NUMBER(canon_debug_message, 0xE080A2D5) /* DebugMsg: writes a line to Canon's log */
#define CANON_BZERO CANON_NUMBER(canon_bzero, 0xE080B0ED) /* fills a range with zeros */
#define CANON_UNIT_USERS_ADD CANON_NUMBER(canon_unit_users_add, 0xE08937AB) /* one user more for each unit in a list, so none of them loses its clock (list) */
#define CANON_UNIT_USERS_REMOVE CANON_NUMBER(canon_unit_users_remove, 0xE08937D9) /* one user less for each unit in a list (list) */
#define CANON_UIOPE_POST_KEY CANON_NUMBER(canon_uiope_post_key, 0xE08ABFF5) /* key handler of UiOpe that posts the key as a GUI event */
#define CANON_AUDIO_BEEP_START CANON_NUMBER(canon_audio_beep_start, 0xE08B1971) /* SE_BeepStart: plays a sound */
#define CANON_RSC_ALLOCATE CANON_NUMBER(canon_rsc_allocate, 0xE099D297) /* AllocateContinuousMemoryResource(bytes, callback, context, type) */
#define CANON_RSC_FREE CANON_NUMBER(canon_rsc_free, 0xE099D2C5) /* FreeMemoryResource(suite, callback, context) */
#define CANON_MENU_DIALOG_OF_PAGE CANON_NUMBER(canon_menu_dialog_of_page, 0xE09D0A19) /* the dialog that shows a page of the menu */
#define CANON_WAVEFORM_AREA CANON_NUMBER(canon_waveform_area, 0xE09ED089) /* waveform unit: size of the picture and kind of diagram */
#define CANON_WAVEFORM_LEVELS CANON_NUMBER(canon_waveform_levels, 0xE09ED25F) /* waveform unit: which part of the brightness fills the diagram */
#define CANON_WAVEFORM_SPOT CANON_NUMBER(canon_waveform_spot, 0xE09ED2AD) /* waveform unit: a part of the picture with a second trace (select, edges) */
#define CANON_WAVEFORM_LINE CANON_NUMBER(canon_waveform_line, 0xE09ED2B1) /* waveform unit: one line of the picture instead of all */
#define CANON_FM_RESIZE_INFO CANON_NUMBER(canon_fm_resize_info, 0xE0A08BD1) /* FM_GetFileObjectForResize(handle, info): odd means error */
#define CANON_GUI_TIMER CANON_NUMBER(canon_gui_timer, 0xE0A0D775) /* a call on Canon's GUI task after a time (ms, function, function when it is cancelled, argument): odd means error */
#define CANON_COUNTER_EMPTY CANON_NUMBER(canon_counter_empty, 0xE0A2101B) /* Canon's own receiver at COUNTER_RECEIVER */
#define CANON_WAVEFORM_START CANON_NUMBER(canon_waveform_start, 0xE0A21899) /* waveform unit: into which memory the next pictures are counted; all 0 stops it */
#define CANON_WAVEFORM_ON_DONE CANON_NUMBER(canon_waveform_on_done, 0xE0A218FD) /* waveform unit: whom to call when a map is written (function, argument) */
#define CANON_MENU_NAME_ROW CANON_NUMBER(canon_menu_name_row, 0xE0A3146B) /* gives a row of the menu its name (dialog, item, entry) */
#define CANON_COUNTER_RECEIVER_SET CANON_NUMBER(canon_counter_receiver_set, 0xE0A3C3DD) /* names who is told when the counter of the waveform unit is empty (unit, 1, function, argument) */
#define CANON_COUNTER_MATRIX CANON_NUMBER(canon_counter_matrix, 0xE0A3C75D) /* the matrix from the colours of the picture to red, green and blue (unit, 13 words) */
#define CANON_COUNTER_INTERRUPT CANON_NUMBER(canon_counter_interrupt, 0xE0A3D057) /* Canon's handler of the interrupt "the counter is empty" */
#define CANON_MENU_ROW CANON_NUMBER(canon_menu_row, 0xE0A56383) /* row 0 to 6 of the page that is shown: number of its entry, number of its item in the dialog */
#define CANON_LIVE_READER_RECEIVER CANON_NUMBER(canon_live_reader_receiver, 0xE0AAF3A7) /* Canon's receiver for the end of the live view's reader */
#define CANON_REC_PRESS_CALLER CANON_NUMBER(canon_rec_press_caller, 0xE0B0B883) /* return address behind the call that a press of the REC button makes */
#define CANON_REC_CONFIRMED_CALLER CANON_NUMBER(canon_rec_confirmed_caller, 0xE0B0BD2D) /* return address behind the call that a really started recording makes */
#define CANON_HISTOGRAM_SHOW CANON_NUMBER(canon_histogram_show, 0xE0B0CDC5) /* shows or hides that dialog (1 or 0) */
#define CANON_REASON_OPEN CANON_NUMBER(canon_reason_open, 0xE0BB4E97) /* opens Canon's screen that says why something cannot be used (number of a text, 0, state) */
#define CANON_REASON_MAKE CANON_NUMBER(canon_reason_make, 0xE0BE7D51) /* the state for REASON_OPEN (456 bytes of zero, 1, 30, 33) */
#define CANON_TEXT_CERTIFICATION_LOGO CANON_NUMBER(canon_text_certification_logo, 0xE35B07BC) /* the English text "Certification Logo Display", only compared */
#define CANON_TEXT_MANUAL_URL CANON_NUMBER(canon_text_manual_url, 0xE368A9D9) /* the English text "Manual/software URL", only compared */
#endif
