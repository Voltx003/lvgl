#include "ui.h"
#include <math.h>
#include <Arduino.h> // For map() if needed or general types

static lv_obj_t * screen_obj;
static lv_obj_t * page_splash;
static lv_obj_t * page_chat;
static lv_obj_t * chat_list;
static lv_obj_t * ta_input;
static lv_obj_t * kb_input;

static ui_send_cb_t send_cb = NULL;

// Cube Animation Variables
static lv_timer_t * cube_timer;
static lv_obj_t * cube_lines[12];
static float cube_angle = 0.0f;

// 3D Cube Logic
typedef struct {
    float x, y, z;
} Point3D;

typedef struct {
    int x, y;
} Point2D;

static Point3D vertices[8] = {
    {-1, -1, -1}, {1, -1, -1}, {1, 1, -1}, {-1, 1, -1},
    {-1, -1, 1},  {1, -1, 1},  {1, 1, 1},  {-1, 1, 1}
};

static const int edges[12][2] = {
    {0,1}, {1,2}, {2,3}, {3,0}, // Back face
    {4,5}, {5,6}, {6,7}, {7,4}, // Front face
    {0,4}, {1,5}, {2,6}, {3,7}  // Connecting lines
};

static Point2D project(Point3D p, int width, int height, float scale) {
    Point2D p2d;
    // Simple weak perspective projection
    p2d.x = (int)(p.x * scale) + width / 2;
    p2d.y = (int)(p.y * scale) + height / 2;
    return p2d;
}

static Point3D rotate(Point3D p, float angleX, float angleY) {
    Point3D r;
    // Rotate Y
    float cz = cos(angleY);
    float sz = sin(angleY);
    float x_rot = p.x * cz - p.z * sz;
    float z_rot = p.x * sz + p.z * cz;

    // Rotate X
    float cx = cos(angleX);
    float sx = sin(angleX);
    float y_rot = p.y * cx - z_rot * sx;
    float z_final = p.y * sx + z_rot * cx;

    r.x = x_rot;
    r.y = y_rot;
    r.z = z_final;
    return r;
}

static void cube_anim_cb(lv_timer_t * timer) {
    if (lv_obj_has_flag(page_splash, LV_OBJ_FLAG_HIDDEN)) return;

    cube_angle += 0.05f;
    int width = lv_obj_get_width(page_splash);
    int height = lv_obj_get_height(page_splash);
    float scale = width / 4.0f;

    Point2D proj_points[8];

    for(int i=0; i<8; i++) {
        Point3D r = rotate(vertices[i], cube_angle, cube_angle * 0.7f);
        proj_points[i] = project(r, width, height - 100, scale); // Offset slightly up
    }

    static lv_point_precise_t line_points[12][2]; // Static to keep memory valid for lvgl

    for(int i=0; i<12; i++) {
        int idx1 = edges[i][0];
        int idx2 = edges[i][1];

        line_points[i][0].x = proj_points[idx1].x;
        line_points[i][0].y = proj_points[idx1].y;
        line_points[i][1].x = proj_points[idx2].x;
        line_points[i][1].y = proj_points[idx2].y;

        lv_line_set_points(cube_lines[i], line_points[i], 2);
    }
}

// Event Handlers
static void btn_enter_cb(lv_event_t * e) {
    lv_obj_add_flag(page_splash, LV_OBJ_FLAG_HIDDEN);
    lv_obj_remove_flag(page_chat, LV_OBJ_FLAG_HIDDEN);
}

static void ta_event_cb(lv_event_t * e) {
    lv_event_code_t code = lv_event_get_code(e);
    lv_obj_t * ta = (lv_obj_t *)lv_event_get_target(e);

    if(code == LV_EVENT_FOCUSED) {
        if(kb_input) {
             lv_keyboard_set_textarea(kb_input, ta);
             lv_obj_remove_flag(kb_input, LV_OBJ_FLAG_HIDDEN);
        }
    }
    if(code == LV_EVENT_DEFOCUSED) {
        if(kb_input) {
            lv_keyboard_set_textarea(kb_input, NULL);
            lv_obj_add_flag(kb_input, LV_OBJ_FLAG_HIDDEN);
        }
    }
}

static void send_btn_cb(lv_event_t * e) {
    const char * txt = lv_textarea_get_text(ta_input);
    if(strlen(txt) == 0) return;

    ui_add_message_user(txt);

    if(send_cb) {
        send_cb(txt);
    }

    lv_textarea_set_text(ta_input, "");
}

// UI Setup
void ui_init() {
    screen_obj = lv_scr_act();
    lv_obj_set_style_bg_color(screen_obj, lv_color_hex(0x000000), LV_PART_MAIN);

    // --- Page 1: Splash ---
    page_splash = lv_obj_create(screen_obj);
    lv_obj_set_size(page_splash, LV_PCT(100), LV_PCT(100));
    lv_obj_set_style_bg_color(page_splash, lv_color_hex(0x0a0a1a), 0); // Dark space blue
    lv_obj_set_style_border_width(page_splash, 0, 0);
    lv_obj_clear_flag(page_splash, LV_OBJ_FLAG_SCROLLABLE);

    // Stars (Simple Labels)
    for(int i=0; i<20; i++) {
        lv_obj_t * star = lv_obj_create(page_splash);
        lv_obj_set_size(star, 2, 2);
        lv_obj_set_style_bg_color(star, lv_color_white(), 0);
        lv_obj_set_pos(star, random(0, 240), random(0, 320));
        lv_obj_set_style_border_width(star, 0, 0);
    }

    // Cube Lines
    static lv_style_t style_line;
    lv_style_init(&style_line);
    lv_style_set_line_width(&style_line, 2);
    lv_style_set_line_color(&style_line, lv_color_hex(0x00FFFF)); // Cyan
    lv_style_set_line_rounded(&style_line, true);

    for(int i=0; i<12; i++) {
        cube_lines[i] = lv_line_create(page_splash);
        lv_obj_add_style(cube_lines[i], &style_line, 0);
    }

    cube_timer = lv_timer_create(cube_anim_cb, 50, NULL);

    // Enter Button
    lv_obj_t * btn = lv_button_create(page_splash);
    lv_obj_set_size(btn, 140, 50);
    lv_obj_align(btn, LV_ALIGN_BOTTOM_MID, 0, -40);
    lv_obj_set_style_bg_color(btn, lv_color_hex(0x007ACC), 0);
    lv_obj_set_style_radius(btn, 25, 0);
    lv_obj_add_event_cb(btn, btn_enter_cb, LV_EVENT_CLICKED, NULL);

    lv_obj_t * label = lv_label_create(btn);
    lv_label_set_text(label, "Start Chat");
    lv_obj_center(label);

    // --- Page 2: Chat ---
    page_chat = lv_obj_create(screen_obj);
    lv_obj_set_size(page_chat, LV_PCT(100), LV_PCT(100));
    lv_obj_set_style_bg_color(page_chat, lv_color_hex(0x101020), 0);
    lv_obj_set_style_border_width(page_chat, 0, 0);
    lv_obj_add_flag(page_chat, LV_OBJ_FLAG_HIDDEN); // Initially hidden

    // Header
    lv_obj_t * header = lv_obj_create(page_chat);
    lv_obj_set_size(header, LV_PCT(100), 40);
    lv_obj_set_style_bg_color(header, lv_color_hex(0x202030), 0);
    lv_obj_set_style_border_width(header, 0, 0);
    lv_obj_align(header, LV_ALIGN_TOP_MID, 0, 0);

    lv_obj_t * header_lbl = lv_label_create(header);
    lv_label_set_text(header_lbl, "AI Assistant");
    lv_obj_center(header_lbl);
    lv_obj_set_style_text_color(header_lbl, lv_color_white(), 0);

    // Chat List Container
    chat_list = lv_obj_create(page_chat);
    lv_obj_set_size(chat_list, LV_PCT(100), 180); // Adjust based on screen height
    lv_obj_align(chat_list, LV_ALIGN_TOP_MID, 0, 45);
    lv_obj_set_flex_flow(chat_list, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_style_bg_opa(chat_list, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(chat_list, 0, 0);
    lv_obj_set_style_pad_all(chat_list, 5, 0);

    // Input Area
    ta_input = lv_textarea_create(page_chat);
    lv_obj_set_size(ta_input, 170, 40);
    lv_obj_align(ta_input, LV_ALIGN_BOTTOM_LEFT, 5, -5);
    lv_textarea_set_placeholder_text(ta_input, "Type here...");
    lv_obj_set_style_radius(ta_input, 20, 0);
    lv_obj_add_event_cb(ta_input, ta_event_cb, LV_EVENT_ALL, NULL);

    lv_obj_t * btn_send = lv_button_create(page_chat);
    lv_obj_set_size(btn_send, 50, 40);
    lv_obj_align(btn_send, LV_ALIGN_BOTTOM_RIGHT, -5, -5);
    lv_obj_set_style_bg_color(btn_send, lv_color_hex(0x00CC7A), 0);
    lv_obj_set_style_radius(btn_send, 20, 0);
    lv_obj_add_event_cb(btn_send, send_btn_cb, LV_EVENT_CLICKED, NULL);

    lv_obj_t * btn_send_lbl = lv_label_create(btn_send);
    lv_label_set_text(btn_send_lbl, ">");
    lv_obj_center(btn_send_lbl);

    // Keyboard (Hidden by default)
    kb_input = lv_keyboard_create(screen_obj);
    lv_obj_add_flag(kb_input, LV_OBJ_FLAG_HIDDEN);
}

void ui_add_message_user(const char* text) {
    lv_obj_t * container = lv_obj_create(chat_list);
    lv_obj_set_width(container, LV_PCT(90));
    lv_obj_set_height(container, LV_SIZE_CONTENT);
    lv_obj_set_style_bg_color(container, lv_color_hex(0x007ACC), 0);
    lv_obj_set_style_radius(container, 15, 0);
    lv_obj_set_style_border_width(container, 0, 0);
    lv_obj_align(container, LV_ALIGN_TOP_RIGHT, 0, 0); // Align to right (flex will handle flow, but we can use self-align if needed)
    // Actually in flex column, alignment is handled by properties.
    // To make it look like "right", we can set margin-left auto.
    // But LVGL 8 flex approach:
    // We'll just set the BG color diff.

    lv_obj_t * lbl = lv_label_create(container);
    lv_label_set_text(lbl, text);
    lv_label_set_long_mode(lbl, LV_LABEL_LONG_WRAP);
    lv_obj_set_width(lbl, LV_PCT(95));
    lv_obj_set_style_text_color(lbl, lv_color_white(), 0);

    lv_obj_scroll_to_view(container, LV_ANIM_ON);
}

void ui_add_message_bot(const char* text) {
    lv_obj_t * container = lv_obj_create(chat_list);
    lv_obj_set_width(container, LV_PCT(90));
    lv_obj_set_height(container, LV_SIZE_CONTENT);
    lv_obj_set_style_bg_color(container, lv_color_hex(0x404040), 0);
    lv_obj_set_style_radius(container, 15, 0);
    lv_obj_set_style_border_width(container, 0, 0);

    lv_obj_t * lbl = lv_label_create(container);
    lv_label_set_text(lbl, text);
    lv_label_set_long_mode(lbl, LV_LABEL_LONG_WRAP);
    lv_obj_set_width(lbl, LV_PCT(95));
    lv_obj_set_style_text_color(lbl, lv_color_white(), 0);

    lv_obj_scroll_to_view(container, LV_ANIM_ON);
}

void ui_set_send_cb(ui_send_cb_t cb) {
    send_cb = cb;
}
