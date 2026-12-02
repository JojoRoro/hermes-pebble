// Host-only tests using the real SDK declarations and production parser/storage.
#define main watch_application_main
#include "../src/c/hermes_pt2.c"
#undef main
#include <assert.h>

static uint8_t stored[32][256];
static size_t sizes[32];
static bool fail_writes;
static bool touch_enabled;
static bool quiet;
static unsigned reply_pulses;
bool quiet_time_is_active(void) { return quiet; }
void vibes_short_pulse(void) { reply_pulses++; }
void app_touch_navigation_enable(bool enabled) { touch_enabled = enabled; }

bool persist_exists(const uint32_t key) { return key < 32 && sizes[key] != 0; }
int persist_read_data(const uint32_t key, void *buffer, const size_t size) {
  if (!persist_exists(key)) return -1;
  size_t count = size < sizes[key] ? size : sizes[key];
  memcpy(buffer, stored[key], count);
  return (int)count;
}
int persist_write_data(const uint32_t key, const void *data, const size_t size) {
  if (fail_writes || key >= 32 || size > 256) return -1;
  memcpy(stored[key], data, size);
  sizes[key] = size;
  return (int)size;
}
status_t persist_delete(const uint32_t key) {
  if (key >= 32) return -1;
  sizes[key] = 0;
  return 0;
}

int main(void) {
  assert(app_buffers_init()); // main() allocates these before anything else runs.
  s_visible_output = calloc(UI_RESULT_TEXT_SIZE + 1u, 1u);
  assert(s_visible_output != NULL);
  // Up is an explicit playback request only at the true beginning of an answer.
  s_screen = HERMES_SCREEN_RESULT;
  s_visible_capture_id = 42;
  s_visible_item_kind = HERMES_ITEM_KIND_REQUEST;
  s_visible_status = HERMES_STATUS_COMPLETED;
  strcpy(s_visible_output, "Saved text-only reply");
  assert(voice_shortcut_available(false));
  assert(!voice_shortcut_available(true));
  s_scroll_offset = 1;
  assert(!voice_shortcut_available(false));
  s_scroll_offset = 0;
  s_result_window_offset = 8192;
  assert(!voice_shortcut_available(false));
  s_result_window_offset = 0;
  s_visible_item_kind = HERMES_ITEM_KIND_NOTE;
  assert(!voice_shortcut_available(false));
  s_visible_item_kind = HERMES_ITEM_KIND_REQUEST;
  s_visible_status = HERMES_STATUS_WORKING;
  assert(!voice_shortcut_available(false));
  s_visible_status = HERMES_STATUS_COMPLETED;
  s_voice_play_pending = true;
  assert(!voice_shortcut_available(false));
  s_voice_play_pending = false;
  s_screen = HERMES_SCREEN_STATUS;
  assert(!voice_shortcut_available(false));
  // One short pulse on completion, including after leaving the status screen.
  s_reply_notify_capture_id = 42;
  cancel_auto_result();
  s_visible_capture_id = 99; // Reading a different answer still permits completion delivery.
  InboundTransfer completion = { .kind = HERMES_KIND_STATUS_UPDATE, .capture_id = 42 };
  assert(inbound_correlation_matches(&completion));
  completion.capture_id = 43;
  assert(!inbound_correlation_matches(&completion));
  notify_reply_arrival(43, HERMES_STATUS_COMPLETED);
  notify_reply_arrival(42, HERMES_STATUS_WORKING);
  assert(reply_pulses == 0 && s_reply_notify_capture_id == 42);
  notify_reply_arrival(42, HERMES_STATUS_COMPLETED);
  notify_reply_arrival(42, HERMES_STATUS_COMPLETED);
  s_reply_notify_capture_id = 42; // Resuming a pending receipt must not buzz twice.
  notify_reply_arrival(42, HERMES_STATUS_COMPLETED);
  assert(reply_pulses == 1 && s_reply_notify_capture_id == 0);
  quiet = true;
  s_reply_notify_capture_id = 44;
  notify_reply_arrival(44, HERMES_STATUS_COMPLETED);
  quiet = false;
  notify_reply_arrival(44, HERMES_STATUS_COMPLETED);
  assert(reply_pulses == 1 && s_reply_notify_capture_id == 0);
  uint32_t value = 999;
  assert(!storage_read_u32(20, &value));
  assert(value == 999);
  fail_writes = true;
  assert(!storage_write_u32(20, 42));
  fail_writes = false;
  assert(storage_write_u32(20, 42));
  assert(storage_read_u32(20, &value) && value == 42);
  sizes[20] = 2;
  assert(!storage_read_u32(20, &value));

  s_counter = 1u;
  PendingCapture capture = { .operation = HERMES_PENDING_REQUEST, .capture_id = mix_capture_id(s_counter),
    .transfer_id = 9, .generation = 0, .length = 1024 };
  memset(capture.text, 'a', capture.length);
  assert(storage_save_pending(&capture));
  s_identity_valid = true;
  uint32_t later_capture;
  assert(storage_next_capture_id(&later_capture) && later_capture != capture.capture_id);
  assert(storage_load_pending());
  assert(s_pending.capture_id == capture.capture_id && s_pending.generation == 0 && s_pending.length == 1024);
  assert(memcmp(s_pending.text, capture.text, 1024) == 0);
  stored[HERMES_STORAGE_KEY_CHUNK_BASE][1] ^= 1;
  assert(!storage_load_pending());
  fail_writes = true;
  assert(!storage_save_pending(&capture));
  fail_writes = false;

  const char *result = "{\"captureId\":5,\"itemId\":2,\"state\":7,\"output\":\"quoted \\\"more\\\":true and \\ud83d\\ude80\",\"more\":false}";
  s_result_more = 0;
  assert(parse_result_payload(result, (uint16_t)strlen(result)));
  result_reset();
  assert(result_append_page(0, (uint32_t)strlen(s_result_page), false));
  assert(strcmp(s_visible_output, "quoted \"more\":true and \xf0\x9f\x9a\x80") == 0);
  assert(s_result_more == 0);
  // Transfer chunks form one UTF-8 answer; offsets count decoded bytes, not
  // JSON escape characters. Invalid chunks cannot duplicate or skip text.
  result_reset();
  const char *first_page = "{\"captureId\":5,\"output\":\"quoted \\\"text\\\" \\ud83d\\ude80\\n\",\"more\":true}";
  assert(parse_result_payload(first_page, (uint16_t)strlen(first_page)));
  uint32_t first_bytes = (uint32_t)strlen(s_result_page);
  uint32_t total_bytes = first_bytes + 4;
  assert(result_append_page(0, total_bytes, true));
  assert(s_result_next_offset == first_bytes && s_result_prefetch);
  strcpy(s_result_page, "end.");
  assert(!result_append_page(first_bytes - 1, total_bytes, false));
  assert(!result_append_page(first_bytes, total_bytes - 1, false));
  assert(!result_append_page(first_bytes, total_bytes, true));
  assert(s_result_next_offset == first_bytes);
  assert(result_append_page(first_bytes, total_bytes, false));
  assert(strcmp(s_visible_output, "quoted \"text\" \xf0\x9f\x9a\x80\nend.") == 0);
  assert(!s_result_more && !s_result_prefetch);
  s_result_page[0] = '\0';
  assert(!result_append_page(total_bytes, total_bytes + 1, true));
  // Larger than one RAM window: every unread byte remains fetchable; no silent
  // truncation or offset advancement when the next chunk does not fit.
  result_reset();
  memset(s_result_page, 'a', UI_RESULT_BUFFER_SIZE);
  s_result_page[UI_RESULT_BUFFER_SIZE] = '\0';
  for (unsigned i = 0; i < UI_RESULT_TEXT_SIZE / UI_RESULT_BUFFER_SIZE; i++) {
    assert(result_append_page(s_result_next_offset, 20000, true));
  }
  uint32_t last_offset = s_result_next_offset;
  assert(strlen(s_visible_output) > 7000);
  assert(result_append_page(last_offset, 20000, true));
  assert(s_result_window_full && s_result_more && !s_result_prefetch);
  assert(s_result_next_offset == last_offset && strlen(s_visible_output) == last_offset);
  result_reset();
  s_result_window_end = 768;
  assert(result_append_page(0, 20000, true));
  assert(s_result_more && !s_result_prefetch); // stop at the preceding window's boundary
  assert(!result_append_page(768, 20000, true));
  result_reset();
  const char *recent = "{\"items\":[{\"captureId\":5,\"itemId\":2,\"state\":7,\"kind\":1,\"preview\":\"Hello\"}]}";
  assert(parse_recent_payload(recent, (uint16_t)strlen(recent)));
  assert(s_recent_count == 1 && s_recent_items[0].capture_id == 5);
  assert(!utf8_valid((const uint8_t *)"\xc0\x80", 2));
  assert(utf8_valid((const uint8_t *)"\xf0\x9f\x9a\x80", 4));
  uint8_t lengths[HERMES_MAX_CHUNKS];
  uint16_t offsets[HERMES_MAX_CHUNKS];
  uint8_t count;
  uint8_t text[1024];
  for (size_t i = 0; i < sizeof(text); i += 4) memcpy(text + i, "\xf0\x9f\x9a\x80", 4);
  pending_make_chunk_plan(text, sizeof(text), lengths, offsets, &count);
  assert(count == 6);
  size_t total = 0;
  for (uint8_t i = 0; i < count; i++) {
    assert(lengths[i] <= 192 && utf8_valid(text + offsets[i], lengths[i]));
    total += lengths[i];
  }
  assert(total == sizeof(text));
  // Every navigation state must reach the launcher with rapid Back presses,
  // including recovery with a persisted or corrupt pending capture.
  for (uint8_t screen = HERMES_SCREEN_MENU; screen <= HERMES_SCREEN_SETTINGS; screen++) {
    for (uint8_t previous = HERMES_SCREEN_MENU; previous <= HERMES_SCREEN_SETTINGS; previous++) {
      s_screen = screen;
      s_previous_screen = previous;
      s_exiting = false;
      s_stay_on_menu = false;
      s_pending = capture;
      s_storage_corrupt = true;
      s_phone_probe_id = 123;
      s_outbound.active = true;
      s_outbound.kind = HERMES_KIND_SUBMIT_REQUEST;
      bool exited = false;
      for (int press = 0; press < 3 && !exited; press++) exited = navigation_back();
      assert(exited && s_exiting && !s_outbound.active && s_phone_probe_id == 0);
      assert(memcmp(&s_pending, &capture, sizeof(capture)) == 0);
      assert(s_storage_corrupt); // Back never discards recoverable work.
    }
  }
  touch_navigation_load();
  assert(s_touch_navigation_enabled && touch_enabled);
  assert(touch_navigation_save(false));
  s_touch_navigation_enabled = true;
  touch_navigation_load();
  assert(!s_touch_navigation_enabled && !touch_enabled);
  fail_writes = true;
  assert(!touch_navigation_save(true));
  assert(!s_touch_navigation_enabled && !touch_enabled);
  fail_writes = false;
  assert(touch_navigation_save(true));
  touch_navigation_load();
  assert(s_touch_navigation_enabled && touch_enabled);
  s_exiting = false;
  s_menu_kind = HERMES_MENU_MAIN;
  s_menu_count = 7;
  assert(menu_row_count() == 7); // Settings and Reconnect are both reachable.
  s_menu_count = 6;
  assert(menu_row_count() == 6); // Pending-draft menu also includes Reconnect.

  s_stay_on_menu = false;
  s_visible_capture_id = s_follow_capture_id = 123;
  s_visible_status = HERMES_STATUS_COMPLETED;
  s_visible_error = HERMES_ERROR_NONE;
  s_visible_item_kind = HERMES_ITEM_KIND_REQUEST;
  s_auto_result_requested = false;
  assert(should_auto_fetch_result());
  s_auto_result_requested = true;
  assert(!should_auto_fetch_result()); // repeated status cannot refetch
  s_auto_result_requested = false;
  s_stay_on_menu = true;
  assert(!should_auto_fetch_result()); // explicit Back keeps the menu
  s_stay_on_menu = false;
  s_visible_capture_id++;
  assert(!should_auto_fetch_result()); // another capture cannot steal focus
  s_visible_capture_id--;
  s_visible_item_kind = HERMES_ITEM_KIND_NOTE;
  assert(!should_auto_fetch_result()); // notes do not have Hermes replies
  cancel_auto_result();
  assert(s_follow_capture_id == 0 && s_auto_result_capture_id == 0);

  // Phone-originated probes prompt a correlated watch handshake, without
  // completing an unrelated request or pretending a transport ACK is success.
  InboundTransfer probe = { .kind = HERMES_KIND_HANDSHAKE_ACK, .transfer_id = 51 };
  s_handshake_ready = false;
  s_outbound = (OutboundTransfer){ .active = true, .kind = HERMES_KIND_SUBMIT_REQUEST,
    .transfer_id = 99, .phase = HERMES_OUT_WAIT_RECEIPT };
  assert(queue_phone_probe(&probe));
  assert(s_phone_probe_id == 51 && s_outbound.active && s_outbound.transfer_id == 99);
  assert(!s_handshake_ready);
  s_outbound.kind = HERMES_KIND_HANDSHAKE;
  s_outbound.phase = HERMES_OUT_WAIT_REPLY;
  assert(queue_phone_probe(&probe));
  assert(!s_outbound.active); // Replace a stuck startup handshake at the next timer tick.
  s_outbound.active = true;
  s_outbound.phase = HERMES_OUT_WAIT_CHUNK;
  assert(queue_phone_probe(&probe) && s_outbound.active); // Never overwrite an in-flight outbox.
  probe.correlation_id = 99;
  assert(!queue_phone_probe(&probe));
  s_outbound.expected_kind = HERMES_KIND_HANDSHAKE_ACK;
  assert(inbound_correlation_matches(&probe));
  probe.correlation_id = 98;
  assert(!inbound_correlation_matches(&probe));
  s_exiting = true;
  probe.correlation_id = 0;
  assert(!queue_phone_probe(&probe));

  // Saved text drafts survive unrelated capture counter advances across restarts, while counter
  // rollbacks or tampered counters still fail as corrupt.
  memset(stored, 0, sizeof(stored));
  memset(sizes, 0, sizeof(sizes));
  s_counter = 0u;
  s_install_hash = 0u;
  s_identity_valid = false;
  s_storage_corrupt = false;
  s_exiting = false;
  storage_init();
  assert(s_identity_valid && !s_storage_corrupt && s_counter == 0u);
  uint32_t draft_capture_id = 0u;
  assert(storage_next_capture_id(&draft_capture_id) && draft_capture_id != 0u && s_counter == 1u);
  PendingCapture draft = { .operation = HERMES_PENDING_REQUEST, .capture_id = draft_capture_id,
    .transfer_id = 77u, .generation = 2u, .length = 11u };
  memcpy(draft.text, "hello draft", 12u);
  assert(storage_save_pending(&draft));
  uint32_t unrelated_id1 = 0u, unrelated_id2 = 0u;
  assert(storage_next_capture_id(&unrelated_id1) && storage_next_capture_id(&unrelated_id2));
  assert(s_counter == 3u && unrelated_id1 != draft_capture_id && unrelated_id2 != draft_capture_id);
  memset(&s_pending, 0, sizeof(s_pending));
  s_counter = 0u;
  s_storage_corrupt = false;
  storage_init();
  assert(!s_storage_corrupt && s_counter == 3u && s_pending.operation == HERMES_PENDING_REQUEST);
  assert(s_pending.capture_id == draft_capture_id && strcmp(s_pending.text, "hello draft") == 0);
  uint8_t saved_counter_byte = stored[HERMES_STORAGE_KEY_PENDING_META][28];
  stored[HERMES_STORAGE_KEY_PENDING_META][28] = 2u;
  assert(!storage_load_pending() && s_storage_corrupt);
  stored[HERMES_STORAGE_KEY_PENDING_META][28] = saved_counter_byte;
  assert(storage_load_pending() && !s_storage_corrupt);
  assert(storage_write_u32(HERMES_STORAGE_KEY_COUNTER, 0u));
  storage_init();
  assert(s_storage_corrupt);

  // Foreground actions yield background transfers (rescheduling ink/handshake/audio/result fetch)
  // and report explicit errors for non-background contention or unavailable messaging.
  const char *fg_err = NULL;
  uint8_t yielded = HERMES_KIND_NONE;
  s_app_message_open = true;
  s_exiting = false;
  s_ink_saved = true;
  s_ink_corrupt = false;
  s_ink_sync_requested = false;
  s_outbound = (OutboundTransfer){ .active = true, .kind = HERMES_KIND_INK_BLOCK, .phase = HERMES_OUT_WAIT_REPLY };
  assert(outbound_check_foreground(true, &yielded, &fg_err));
  assert(yielded == HERMES_KIND_INK_BLOCK && !s_outbound.active && s_ink_sync_requested);

  // Handshake yields for foreground actions, preserving phone probe correlation and deferred flag.
  s_phone_probe_id = 0u;
  s_handshake_deferred = false;
  s_outbound = (OutboundTransfer){ .active = true, .kind = HERMES_KIND_HANDSHAKE,
    .phase = HERMES_OUT_WAIT_REPLY, .correlation_id = 88u };
  assert(outbound_check_foreground(true, &yielded, &fg_err));
  assert(yielded == HERMES_KIND_HANDSHAKE && !s_outbound.active && s_phone_probe_id == 88u && s_handshake_deferred);
  // Startup handshake (correlation_id == 0) also sets s_handshake_deferred so it resumes when idle.
  s_phone_probe_id = 0u;
  s_handshake_deferred = false;
  s_outbound = (OutboundTransfer){ .active = true, .kind = HERMES_KIND_HANDSHAKE,
    .phase = HERMES_OUT_WAIT_REPLY, .correlation_id = 0u };
  assert(outbound_check_foreground(true, &yielded, &fg_err));
  assert(yielded == HERMES_KIND_HANDSHAKE && !s_outbound.active && s_phone_probe_id == 0u && s_handshake_deferred);
  // Handshake does not yield itself when yield_handshake == false (start_handshake path).
  s_outbound = (OutboundTransfer){ .active = true, .kind = HERMES_KIND_HANDSHAKE, .phase = HERMES_OUT_WAIT_CHUNK };
  assert(!outbound_check_foreground(false, &yielded, &fg_err));
  assert(yielded == HERMES_KIND_NONE && s_outbound.active && fg_err != NULL);

  // Audio status yields and re-queues pending reply if it matches s_audio_reply.
  s_audio_reply = (AudioReply){ .session = 50u, .request = 60u, .pending = false };
  s_outbound = (OutboundTransfer){ .active = true, .kind = HERMES_KIND_AUDIO_STATUS,
    .phase = HERMES_OUT_RETRY_WAIT, .capture_id = 50u, .correlation_id = 60u };
  assert(outbound_check_foreground(true, &yielded, &fg_err));
  assert(yielded == HERMES_KIND_AUDIO_STATUS && !s_outbound.active && s_audio_reply.pending);

  // Background result fetch yields and clears loading/prefetch/inbound result page state.
  s_result_loading = true;
  s_result_prefetch = true;
  s_inbound = (InboundTransfer){ .active = true, .kind = HERMES_KIND_RESULT_PAGE };
  s_outbound = (OutboundTransfer){ .active = true, .kind = HERMES_KIND_FETCH_RESULT, .phase = HERMES_OUT_WAIT_REPLY };
  assert(outbound_check_foreground(true, &yielded, &fg_err));
  assert(yielded == HERMES_KIND_FETCH_RESULT && !s_outbound.active && !s_result_loading && !s_result_prefetch && !s_inbound.active);

  // Active foreground transfer (SUBMIT_REQUEST) is not clobbered; caller gets busy error.
  s_outbound = (OutboundTransfer){ .active = true, .kind = HERMES_KIND_SUBMIT_REQUEST, .phase = HERMES_OUT_WAIT_RECEIPT };
  fg_err = NULL;
  assert(!outbound_check_foreground(true, &yielded, &fg_err));
  assert(yielded == HERMES_KIND_NONE && s_outbound.active && fg_err != NULL && strstr(fg_err, "in progress"));

  // Closed AppMessage channel reports unavailable error instead of silently returning.
  s_outbound.active = false;
  s_app_message_open = false;
  fg_err = NULL;
  assert(!outbound_check_foreground(true, &yielded, &fg_err));
  assert(fg_err != NULL && strstr(fg_err, "unavailable"));

  puts("Watch storage, parser, UTF-8, Back navigation, menu, handshake, draft recovery, and outbound contention checks passed");
  free(s_visible_output);
  return 0;
}
