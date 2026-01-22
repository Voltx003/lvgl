#ifndef UI_H
#define UI_H

#include <lvgl.h>

// UI Initialization
void ui_init();

// Chat Interface
void ui_add_message_user(const char* text);
void ui_add_message_bot(const char* text);

// Callback setting for sending messages
typedef void (*ui_send_cb_t)(const char* text);
void ui_set_send_cb(ui_send_cb_t cb);

#endif
