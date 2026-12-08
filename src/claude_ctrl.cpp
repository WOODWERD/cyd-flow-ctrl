// Claude Ctrl — a talk button for Claude on the Cheap Yellow Display (ESP32-2432S028R).
// Unofficial. Not affiliated with Anthropic.
//
// The board pairs with the computer (Mac, or PC with -DHOST_WIN) as a Bluetooth keyboard named "Claude Ctrl" and sends Claude's own keys.
// A switch on the face chooses which Claude it is driving:
//
//   APP       the Claude desktop app (chat window and Code tab)
//             TALK      taps Cmd+D (Toggle dictation); tap again to stop
//             STOP      Esc (reads CANCEL while listening: Esc cancels a dictation)
//             SEND      Return
//             SEND NOW  Cmd+Return            <- not confirmed in the app yet (spec Q11)
//   TERMINAL  Claude Code in a terminal
//             TALK      holds the talk chord while your finger is down (hold to talk)
//             STOP      Esc
//             SEND      Return
//             SEND NOW  Ctrl+Return
//
// The terminal talk chord is a stand-in, Opt+K (spec Q8). Claude Code's default is Space, which types
// a space anywhere else, so the chord is bound once in ~/.claude/keybindings.json:
//   { "bindings": [ { "context": "Chat", "bindings": { "meta+k": "voice:pushToTalk" } } ] }
// Change TERM_TALK_* below and that file together.
//
// The board has no return channel: it cannot see Claude. "Listening" is what the board believes.
// A long press on TALK while listening resets that belief and sends no key.
//
// Face: three 80 px rows (four in portrait), 64 px targets, 16 px between them. Greys from WOODWERD
// Digital; round corners as Flow Ctrl and Claude's orange as the accent (2026-12-01). Talk is the
// pill: an orange edge at rest, solid orange while listening. The switch is a lozenge with a knob. Built with -DTHEME_LIGHT for the Light tokens.
// This file is the Claude Ctrl firmware; src/main.cpp is Flow Ctrl. platformio.ini picks one per build.
// The Bluetooth keyboard (ble_kbd), LVGL setup and the WOODWERD badge are shared.

#include <Arduino.h>
#include <lvgl.h>
#include <TFT_eSPI.h>
#include <XPT2046_Touchscreen.h>
#include <Preferences.h>
#include "ble_kbd.h"
#include "claude_version.h"

LV_IMAGE_DECLARE(logo_woodwerd);   // 240x111 A8 badge, tools/make_logo.py
LV_FONT_DECLARE(font_inter_10m);   // tools/make_fonts.py
LV_FONT_DECLARE(font_inter_16m);
LV_FONT_DECLARE(font_inter_26m);
LV_FONT_DECLARE(font_jbm_10);
LV_FONT_DECLARE(font_jbm_16);
#define F_FINE  (&font_inter_10m)
#define F_WORD  (&font_inter_16m)
#define F_BIG   (&font_inter_26m)
#define F_MONO  (&font_jbm_10)
#define F_MONO2 (&font_jbm_16)

// ---------------- tokens (WOODWERD Digital) ----------------
#ifndef THEME_LIGHT
#define T_GROUND   0x0B0B0A
#define T_SURFACE  0x161615
#define T_BLOCK    0xEDEAE4
#define T_ON_BLOCK 0x0B0B0A
#define T_INK      0xEDEAE4
#define T_INK2     0xA39F97
#define T_MUTED    0x8A867E
#define T_RULE     0x3A3936
#define T_HAIR     0x2A2A28
#define T_CONTROL  0x6E6B65
#define T_ALERT    0xFF6B57
#else
#define T_GROUND   0xF4F3F0
#define T_SURFACE  0xFCFBF9
#define T_BLOCK    0x161616
#define T_ON_BLOCK 0xFCFBF9
#define T_INK      0x161616
#define T_INK2     0x3A3A38
#define T_MUTED    0x565653
#define T_RULE     0xC9C8C3
#define T_HAIR     0xDEDDD8
#define T_CONTROL  0x82827E
#define T_ALERT    0xBF1200
#endif
#define T_ACCENT    0xD97757       // Claude's orange: the mark, Talk's edge, and the fill while listening
#define T_ON_ACCENT 0x0B0B0A
#define R_BTN  12                  // button corners, as Flow Ctrl
#define R_PILL 32                  // Talk and the switch: full round on a 64 px target
static inline lv_color_t C(uint32_t hex) { return lv_color_hex(hex); }
#define RGB565(h) ((uint16_t)((((h) >> 8) & 0xF800) | (((h) >> 5) & 0x07E0) | (((h) >> 3) & 0x001F)))

// ---------------- the keys ----------------
#ifdef HOST_WIN
// Windows host. The app's talk key is taken to be Ctrl+D, the Windows twin of the Mac's Cmd+D:
// not yet checked against the Windows app's own shortcut list (spec Q13).
#define HOST_NAME "PC"
#define SEND_KEY_NAME "ENTER"
#define APP_TALK_MODS   MOD_CTRL
#define APP_TALK_KEY    KEY_D
#define APP_TALK_SHORT  "Ctrl D"
#define APP_TALK_LONG   "Ctrl + D"
#define APP_NOW_MODS    MOD_CTRL         // Send now: Ctrl+Enter (spec Q11, to check at the bench)
#ifndef TERM_TALK_MODS
#define TERM_TALK_MODS  MOD_OPT          // Alt
#define TERM_TALK_KEY   KEY_K
#define TERM_TALK_SHORT "Alt K"
#define TERM_TALK_LONG  "Alt + K"
#endif
#else
#define HOST_NAME "Mac"
#define SEND_KEY_NAME "RETURN"
// Desktop app: Toggle dictation
#define APP_TALK_MODS   MOD_CMD
#define APP_TALK_KEY    KEY_D
#define APP_TALK_SHORT  "Cmd D"
#define APP_TALK_LONG   "Cmd + D"
#define APP_NOW_MODS    MOD_CMD          // Send now: Cmd+Return (spec Q11, to check at the bench)
// Claude Code in a terminal: voice:pushToTalk, bound by the owner (spec Q8, a stand-in)
#ifndef TERM_TALK_MODS
#define TERM_TALK_MODS  MOD_OPT
#define TERM_TALK_KEY   KEY_K
#define TERM_TALK_SHORT "Opt K"
#define TERM_TALK_LONG  "Opt + K"
#endif
#endif
#define TERM_NOW_MODS   MOD_CTRL         // Send now: Ctrl+Return (chat:sendNow)

// ---------------- hardware ----------------
static int SCREEN_W = 320;
static int SCREEN_H = 240;
#define XPT_IRQ 36
#define XPT_MOSI 32
#define XPT_MISO 39
#define XPT_CLK 25
#define XPT_CS 33
#define LED_R 4
#define LED_G 16
#define LED_B 17
#define BL_PIN 21
#define BL_CH 0
#define BL_FULL 255
#ifndef PANEL_ROTATION
#define PANEL_ROTATION 1     // 1 = landscape (USB on the left), 3 = flipped, 0 = portrait, 2 = portrait flipped
#endif
#ifndef BLE_NAME
#define BLE_NAME "Claude Ctrl"
#endif

TFT_eSPI tft = TFT_eSPI(320, 240);
SPIClass touchSpi = SPIClass(VSPI);
XPT2046_Touchscreen touch(XPT_CS, XPT_IRQ);
uint16_t tMinX = 300, tMaxX = 3800, tMinY = 300, tMaxY = 3800;

#define DRAW_BUF_SIZE (320 * 240 / 10 * (LV_COLOR_DEPTH / 8))
static uint8_t* draw_buf;
static lv_display_t* disp = nullptr;
static Preferences uiPrefs;      // NVS "claudectrl": "rot" and "target". Kept by an update at 0x10000.
static uint8_t rot = PANEL_ROTATION;
static inline bool portrait() { return (rot & 1) == 0; }
static uint32_t lastTick = 0;

// ---------------- state ----------------
enum Target : uint8_t { TGT_APP = 0, TGT_TERM = 1 };
enum Cap : uint8_t { CAP_IDLE, CAP_APP_LISTEN, CAP_TERM_HOLD };
static Target target = TGT_APP;
static Cap cap = CAP_IDLE;
static uint32_t capStart = 0;
static bool wasConnected = false;
static bool swallowClick = false;        // the release that follows a long-press reset is not a tap
static const char* flashWord = nullptr;  // a short confirmation in the state line ("Sent")
static uint32_t flashUntil = 0;

// ---------------- widgets ----------------
static lv_obj_t *lblState, *lblTime, *lblFine, *lblKey;
static lv_obj_t *segBox, *segApp, *segTerm;
static lv_obj_t *btnTalk, *lblTalk, *lblTalkHint, *pairBox, *lblPair1, *lblPair2;
static lv_obj_t *btnStop, *lblStop, *btnSend, *btnNow;
static lv_obj_t* overlay = nullptr;

// ---------------- display / touch glue ----------------
static void flush_cb(lv_display_t* d, const lv_area_t* a, uint8_t* px) {
  uint32_t w = lv_area_get_width(a), h = lv_area_get_height(a);
  tft.startWrite();
  tft.setAddrWindow(a->x1, a->y1, w, h);
  tft.pushPixels((uint16_t*)px, w * h);
  tft.endWrite();
  lv_display_flush_ready(d);
}
static void touch_read(lv_indev_t*, lv_indev_data_t* data) {
  if (touch.touched()) {
    TS_Point p = touch.getPoint();
    if (p.x < tMinX) tMinX = p.x; if (p.x > tMaxX) tMaxX = p.x;
    if (p.y < tMinY) tMinY = p.y; if (p.y > tMaxY) tMaxY = p.y;
    data->point.x = map(p.x, tMinX, tMaxX, 0, SCREEN_W - 1);
    data->point.y = map(p.y, tMinY, tMaxY, 0, SCREEN_H - 1);
    data->state = LV_INDEV_STATE_PRESSED;
  } else {
    data->state = LV_INDEV_STATE_RELEASED;
  }
}
static void led(bool r, bool g, bool b) {  // active low
  digitalWrite(LED_R, r ? LOW : HIGH);
  digitalWrite(LED_G, g ? LOW : HIGH);
  digitalWrite(LED_B, b ? LOW : HIGH);
}

// ---------------- drawing helpers ----------------
static lv_obj_t* box(lv_obj_t* parent, int x, int y, int w, int h, uint32_t color) {
  lv_obj_t* o = lv_obj_create(parent);
  lv_obj_remove_style_all(o);
  lv_obj_set_pos(o, x, y); lv_obj_set_size(o, w, h);
  lv_obj_set_style_bg_color(o, C(color), 0);
  lv_obj_set_style_bg_opa(o, LV_OPA_COVER, 0);
  lv_obj_remove_flag(o, LV_OBJ_FLAG_SCROLLABLE);
  lv_obj_remove_flag(o, LV_OBJ_FLAG_CLICKABLE);
  return o;
}
// sub = true: an eyebrow or key name inside a button (drawn quieter than the button's word)
static lv_obj_t* label(lv_obj_t* parent, const char* s, const lv_font_t* f, uint32_t color, bool sub = false) {
  lv_obj_t* l = lv_label_create(parent);
  lv_label_set_text(l, s);
  lv_obj_set_style_text_font(l, f, 0);
  lv_obj_set_style_text_color(l, C(color), 0);
  if (sub) { lv_obj_set_user_data(l, (void*)(uintptr_t)1); lv_obj_set_style_text_letter_space(l, 1, 0); }
  return l;
}
static void set_txt(lv_obj_t* l, const char* s) {      // no redraw when nothing changed
  if (strcmp(lv_label_get_text(l), s) != 0) lv_label_set_text(l, s);
}

// A button is square, surface-filled, with a one-pixel border. A fill is a state:
//   REST    surface, control border
//   ON      block fill (the thing that is on, or listening)
//   OFF     not available now: ground, rule border, control-coloured words
//   ON_OFF  on, but locked while listening: rule fill
//   TALK    Talk at rest: surface with the orange edge
//   LIVE    Talk while listening: solid orange
enum Mode : uint8_t { M_NONE = 0, M_REST, M_ON, M_OFF, M_ON_OFF, M_TALK, M_LIVE };
static void paint(lv_obj_t* b, Mode m) {
  if ((Mode)(uintptr_t)lv_obj_get_user_data(b) == m) return;
  lv_obj_set_user_data(b, (void*)(uintptr_t)m);
  uint32_t bg, bd, ink, sub;
  switch (m) {
    case M_ON:     bg = T_BLOCK;   bd = T_BLOCK;   ink = T_ON_BLOCK; sub = T_ON_BLOCK; break;
    case M_OFF:    bg = T_GROUND;  bd = T_RULE;    ink = T_CONTROL;  sub = T_CONTROL;  break;
    case M_ON_OFF: bg = T_RULE;    bd = T_RULE;    ink = T_INK2;     sub = T_INK2;     break;
    case M_TALK:   bg = T_SURFACE; bd = T_ACCENT;  ink = T_INK;      sub = T_MUTED;    break;
    case M_LIVE:   bg = T_ACCENT;  bd = T_ACCENT;  ink = T_ON_ACCENT; sub = T_ON_ACCENT; break;
    default:       bg = T_SURFACE; bd = T_CONTROL; ink = T_INK;      sub = T_MUTED;    break;
  }
  lv_obj_set_style_bg_color(b, C(bg), 0);
  lv_obj_set_style_border_color(b, C(bd), 0);
  for (uint32_t i = 0; i < lv_obj_get_child_count(b); i++) {
    lv_obj_t* c = lv_obj_get_child(b, i);
    lv_obj_set_style_text_color(c, C(lv_obj_get_user_data(c) ? sub : ink), 0);
  }
  if (m == M_OFF || m == M_ON_OFF) lv_obj_add_state(b, LV_STATE_DISABLED);
  else lv_obj_remove_state(b, LV_STATE_DISABLED);
}
static lv_obj_t* make_button(lv_obj_t* parent, int x, int y, int w, int h, lv_event_cb_t cb, void* ud = nullptr) {
  lv_obj_t* b = lv_button_create(parent);
  lv_obj_remove_style_all(b);
  lv_obj_set_pos(b, x, y); lv_obj_set_size(b, w, h);
  lv_obj_set_style_radius(b, R_BTN, 0);
  lv_obj_set_style_bg_opa(b, LV_OPA_COVER, 0);
  lv_obj_set_style_border_width(b, 1, 0);
  lv_obj_set_style_border_color(b, C(T_ACCENT), LV_STATE_PRESSED);   // a touch shows as an orange edge
  lv_obj_set_style_border_width(b, 2, LV_STATE_PRESSED);
  lv_obj_remove_flag(b, LV_OBJ_FLAG_SCROLLABLE);
  if (cb) lv_obj_add_event_cb(b, cb, LV_EVENT_ALL, ud);
  return b;
}
static void stack(lv_obj_t* b, int gap = 2) {          // children in a centred column
  lv_obj_set_layout(b, LV_LAYOUT_FLEX);
  lv_obj_set_flex_flow(b, LV_FLEX_FLOW_COLUMN);
  lv_obj_set_flex_align(b, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
  lv_obj_set_style_pad_row(b, gap, 0);
}

// A part of the switch: a knob when it is on, nothing but its word when it is not.
static void paint_seg(lv_obj_t* b, Mode m) {
  if ((Mode)(uintptr_t)lv_obj_get_user_data(b) == m) return;
  paint(b, m);
  lv_obj_set_style_bg_opa(b, (m == M_ON || m == M_ON_OFF) ? LV_OPA_COVER : LV_OPA_TRANSP, 0);
}

// ---------------- state → screen ----------------
static void flash(const char* word, uint32_t ms = 1400) { flashWord = word; flashUntil = millis() + ms; }

static void render_state() {
  const bool on = BleKbd::connected();
  const bool listening = cap != CAP_IDLE;
  const bool app = target == TGT_APP;

  // status: the state in a word, then which Claude and its talk key
  static char tm[12];
  tm[0] = 0;
  if (!on) set_txt(lblState, "Not paired");
  else if (listening) {
    const uint32_t sec = (millis() - capStart) / 1000;
    snprintf(tm, sizeof tm, "%lu:%02lu", (unsigned long)(sec / 60), (unsigned long)(sec % 60));
    set_txt(lblState, "Listening");
  } else if (flashWord) set_txt(lblState, flashWord);
  else set_txt(lblState, "Ready");
  set_txt(lblTime, tm);
  set_txt(lblFine, app ? "Desktop app \xC2\xB7" : "Claude Code \xC2\xB7");
  set_txt(lblKey, app ? APP_TALK_SHORT : TERM_TALK_SHORT);
  lv_obj_update_layout(lblState);
  lv_obj_align_to(lblTime, lblState, LV_ALIGN_OUT_RIGHT_BOTTOM, 6, -1);
  lv_obj_align_to(lblKey, lblFine, LV_ALIGN_OUT_RIGHT_BOTTOM, 4, -1);

  // the switch: locked while listening, so the target can't change under a talk key
  paint_seg(segApp,  listening ? (app ? M_ON_OFF : M_OFF) : (app ? M_ON : M_REST));
  paint_seg(segTerm, listening ? (app ? M_OFF : M_ON_OFF) : (app ? M_REST : M_ON));
  lv_obj_set_style_border_color(segBox, C(listening ? T_RULE : T_CONTROL), 0);

  // talk, or how to pair
  if (on) { lv_obj_remove_flag(btnTalk, LV_OBJ_FLAG_HIDDEN); lv_obj_add_flag(pairBox, LV_OBJ_FLAG_HIDDEN); }
  else    { lv_obj_add_flag(btnTalk, LV_OBJ_FLAG_HIDDEN);    lv_obj_remove_flag(pairBox, LV_OBJ_FLAG_HIDDEN); }
  set_txt(lblPair1, BleKbd::needsRepair() ? "Pair it again" : "Pair in Bluetooth settings");
  set_txt(lblPair2, BleKbd::needsRepair() ? "Remove Claude Ctrl on the computer, then add it again."
                                          : "Look for Claude Ctrl. The buttons turn on when it connects.");
  set_txt(lblTalk, listening ? "Listening" : app ? "Tap to talk" : "Hold to talk");
  // landscape: the hint sits beside the words, so the long ones take two lines
  const bool tall = portrait();
  set_txt(lblTalkHint, app ? (listening ? "TAP TO STOP" : tall ? "TAP AGAIN TO STOP" : "TAP AGAIN\nTO STOP")
                           : (tall ? "RELEASE TO FINISH" : "RELEASE\nTO FINISH"));
  paint(btnTalk, listening ? M_LIVE : M_TALK);

  // bottom row. Stop is Esc; while the desktop app is listening Esc cancels the dictation.
  set_txt(lblStop, cap == CAP_APP_LISTEN ? "Cancel" : "Stop");
  paint(btnStop, (!on || cap == CAP_TERM_HOLD) ? M_OFF : M_REST);
  paint(btnSend, (!on || listening) ? M_OFF : M_REST);
  paint(btnNow,  (!on || listening) ? M_OFF : M_REST);

#ifndef LED_QUIET
  if (!on) led(false, false, ((millis() / 500) % 4) == 0);   // slow blue blink until paired
  else led(listening, false, false);                         // red while listening
#endif
}

// ---------------- key actions ----------------
static void chord_tap(uint8_t mods, uint8_t key) {   // real-keyboard order: modifiers, key, release
  if (mods) { BleKbd::press(mods); delay(12); }
  BleKbd::press(mods, key);
  delay(45);
  BleKbd::releaseAll();
}
static void talk_event(lv_event_t* e) {
  const lv_event_code_t c = lv_event_get_code(e);
  if (target == TGT_TERM) {                          // hold to talk
    if (c == LV_EVENT_PRESSED && cap == CAP_IDLE) {
      cap = CAP_TERM_HOLD; capStart = millis(); flashWord = nullptr;
      BleKbd::press(TERM_TALK_MODS); delay(12); BleKbd::press(TERM_TALK_MODS, TERM_TALK_KEY);
      render_state();
    } else if ((c == LV_EVENT_RELEASED || c == LV_EVENT_PRESS_LOST) && cap == CAP_TERM_HOLD) {
      BleKbd::releaseAll();
      cap = CAP_IDLE;
      render_state();
    }
    return;
  }
  // desktop app: tap to start, tap to stop. Acts on release.
  if (c == LV_EVENT_PRESSED) swallowClick = false;
  else if (c == LV_EVENT_LONG_PRESSED && cap == CAP_APP_LISTEN) {
    cap = CAP_IDLE; swallowClick = true;             // resync: Claude already stopped; send nothing
    flash("Reset, no key sent", 2000);
    render_state();
  } else if (c == LV_EVENT_CLICKED) {
    if (swallowClick) { swallowClick = false; return; }
    chord_tap(APP_TALK_MODS, APP_TALK_KEY);
    if (cap == CAP_APP_LISTEN) cap = CAP_IDLE;
    else { cap = CAP_APP_LISTEN; capStart = millis(); flashWord = nullptr; }
    render_state();
  }
}
static void stop_event(lv_event_t* e) {
  if (lv_event_get_code(e) != LV_EVENT_CLICKED || cap == CAP_TERM_HOLD) return;   // never under a held key
  BleKbd::tap(0, KEY_ESC);
  if (cap == CAP_APP_LISTEN) { cap = CAP_IDLE; flash("Cancelled"); }
  else flash("Stopped");
  render_state();
}
static void send_event(lv_event_t* e) {
  if (lv_event_get_code(e) != LV_EVENT_CLICKED || cap != CAP_IDLE) return;
  BleKbd::tap(0, KEY_ENTER);
  flash("Sent");
  render_state();
}
static void now_event(lv_event_t* e) {
  if (lv_event_get_code(e) != LV_EVENT_CLICKED || cap != CAP_IDLE) return;
  chord_tap(target == TGT_APP ? APP_NOW_MODS : TERM_NOW_MODS, KEY_ENTER);
  flash("Sent now");
  render_state();
}
// The switch sends no key. It only changes what the other buttons send.
static void switch_event(lv_event_t* e) {
  if (lv_event_get_code(e) != LV_EVENT_CLICKED || cap != CAP_IDLE) return;
  const Target t = (Target)(uintptr_t)lv_event_get_user_data(e);
  if (t == target) return;
  target = t;
  uiPrefs.putUChar("target", (uint8_t)t);
  flashWord = nullptr;
  render_state();
}

// ---------------- splash and About ----------------
static lv_obj_t* forgetBtn = nullptr; static lv_obj_t* forgetLbl = nullptr; static bool forgetArmed = false;
static void overlay_close(lv_event_t*) {
  if (overlay) { lv_obj_delete(overlay); overlay = nullptr; forgetBtn = nullptr; forgetLbl = nullptr; }
}
static void splash_timer(lv_timer_t* t) { lv_timer_delete(t); overlay_close(nullptr); }
static void forget_event(lv_event_t* e) {
  if (lv_event_get_code(e) != LV_EVENT_CLICKED) return;
  if (!forgetArmed) {                                // two taps, so a stray finger can't do it
    forgetArmed = true;
    lv_label_set_text(forgetLbl, "Tap again\nto forget");
    lv_obj_set_style_bg_color(forgetBtn, C(T_ALERT), 0);
    lv_obj_set_style_text_color(forgetLbl, C(T_GROUND), 0);
    return;
  }
  BleKbd::forgetPairing();
  overlay_close(nullptr);
  render_state();
}
static void set_rotation(uint8_t r);
static void ui_build(bool splash);
static void rotate_async(void* p) {                  // after the tap's event: the rebuild deletes the button
  const uint8_t r = (uint8_t)(uintptr_t)p;
  if (cap != CAP_IDLE || r == rot) return;
  uiPrefs.putUChar("rot", r);
  overlay = nullptr; forgetBtn = nullptr; forgetLbl = nullptr;
  lv_obj_clean(lv_layer_top());
  lv_obj_clean(lv_screen_active());
  set_rotation(r);
  ui_build(false);
}
static void orient_event(lv_event_t* e) {
  if (lv_event_get_code(e) == LV_EVENT_CLICKED) lv_async_call(rotate_async, (void*)(uintptr_t)(portrait() ? 1 : 0));
}
static void flip_event(lv_event_t* e) {
  if (lv_event_get_code(e) == LV_EVENT_CLICKED) lv_async_call(rotate_async, (void*)(uintptr_t)(rot ^ 2));
}
static void about_row(int y, const char* k, const char* v, bool mark, const lv_font_t* vf = F_MONO2) {
  const int M = 8;
  if (mark) box(overlay, M, y + 12, 12, 2, T_ACCENT);              // the target that is on
  lv_obj_t* a = label(overlay, k, F_WORD, T_INK2);
  lv_obj_set_pos(a, mark ? M + 18 : M, y + 3);
  lv_obj_t* b = label(overlay, v, vf, T_INK);
  lv_obj_align(b, LV_ALIGN_TOP_RIGHT, -M, y + (vf == F_MONO2 ? 4 : 8));
  box(overlay, M, y + 25, SCREEN_W - 2 * M, 1, T_HAIR);
}
static void show_about(bool splash) {
  if (overlay) return;
  overlay = box(lv_layer_top(), 0, 0, SCREEN_W, SCREEN_H, T_GROUND);
  lv_obj_add_flag(overlay, LV_OBJ_FLAG_CLICKABLE);
  const bool tall = portrait();
  const int M = 8, G = 16, W = SCREEN_W - 2 * M;

  if (splash) {
    const int y0 = tall ? 56 : 16;                   // matches the badge painted before LVGL starts
    lv_obj_t* logo = lv_image_create(overlay);
    lv_image_set_src(logo, &logo_woodwerd);
    lv_obj_set_style_image_recolor(logo, C(T_INK), 0);
    lv_obj_set_style_image_recolor_opa(logo, LV_OPA_COVER, 0);
    lv_obj_align(logo, LV_ALIGN_TOP_MID, 0, y0);
    lv_obj_t* n = label(overlay, "Claude Ctrl", F_BIG, T_INK);
    lv_obj_align(n, LV_ALIGN_TOP_MID, 0, y0 + 120);
    lv_obj_t* v = label(overlay, CL_VERSION " \xC2\xB7 " HOST_NAME, F_MONO, T_INK2);
    lv_obj_align(v, LV_ALIGN_TOP_MID, 0, y0 + 158);
    lv_obj_t* u = label(overlay, "Unofficial. Not affiliated with Anthropic.", F_FINE, T_MUTED);
    lv_obj_align(u, LV_ALIGN_TOP_MID, 0, y0 + 182);
    lv_timer_create(splash_timer, 3000, nullptr);
    return;
  }
  lv_obj_add_event_cb(overlay, overlay_close, LV_EVENT_CLICKED, nullptr);

  lv_obj_t* t = label(overlay, "About", F_BIG, T_INK);
  lv_obj_set_pos(t, M, 6);
  int y = 44;
  about_row(y, "Version", CL_VERSION " \xC2\xB7 " HOST_NAME, false);             y += 26;
  about_row(y, "App talk key", APP_TALK_LONG, target == TGT_APP);               y += 26;
  about_row(y, "Terminal talk key", TERM_TALK_LONG, target == TGT_TERM);        y += 26;
  about_row(y, "Bluetooth", BleKbd::address(), false, tall ? F_MONO : F_MONO2);   // 240 px wide: small size
  y += 26 + 8;

  // Screen shape and side, and forget pairing. Landscape: three across. Portrait: two, then one.
  forgetArmed = false;
  auto btn = [&](int x, int by, int w, const char* txt, lv_event_cb_t cb) {
    lv_obj_t* b = make_button(overlay, x, by, w, 64, cb);
    lv_obj_t* l = label(b, txt, F_WORD, T_INK);
    lv_obj_set_style_text_align(l, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_center(l);
    paint(b, M_REST);
    return b;
  };
  if (tall) {
    const int w2 = (W - G) / 2;
    btn(M, y, w2, "Landscape", orient_event);
    btn(M + w2 + G, y, w2, "Flip", flip_event);
    forgetBtn = btn(M, y + 64 + G, W, "Forget pairing", forget_event);
  } else {
    const int w3 = (W - 2 * G) / 3;
    btn(M, y, w3, "Portrait", orient_event);
    btn(M + w3 + G, y, w3, "Flip", flip_event);
    forgetBtn = btn(M + 2 * (w3 + G), y, W - 2 * (w3 + G), "Forget\npairing", forget_event);
  }
  forgetLbl = lv_obj_get_child(forgetBtn, 0);
  lv_obj_set_style_border_color(forgetBtn, C(T_ALERT), 0);
  lv_obj_set_style_text_color(forgetLbl, C(T_ALERT), 0);

  lv_obj_t* foot = label(overlay, "Tap anywhere else to close", F_FINE, T_MUTED);
  lv_obj_align(foot, LV_ALIGN_BOTTOM_LEFT, M, -3);
}
static void name_event(lv_event_t* e) {
  if (lv_event_get_code(e) == LV_EVENT_LONG_PRESSED && cap == CAP_IDLE) show_about(false);
}

// ---------------- build ----------------
// Landscape 320 x 240, three 80 px rows:  status | switch  ·  TALK  ·  STOP | SEND | SEND NOW
// Portrait  240 x 320, four rows:         status  ·  switch  ·  TALK  ·  STOP | SEND | SEND NOW
static void ui_build(bool splash) {
  lv_obj_t* scr = lv_screen_active();
  lv_obj_set_style_bg_color(scr, C(T_GROUND), 0);
  lv_obj_set_style_bg_opa(scr, LV_OPA_COVER, 0);
  lv_obj_remove_flag(scr, LV_OBJ_FLAG_SCROLLABLE);
  const bool tall = portrait();
  const int M = 8, G = 16, H = 64, CELL = 80, W = SCREEN_W - 2 * M;
  auto rowY = [&](int r) { return r * CELL + M; };

  // --- status: name, state, target and its talk key. Long-press for About. ---
  const int sw = tall ? W : 144;
  lv_obj_t* st = box(scr, M, rowY(0), sw, H, T_GROUND);
  lv_obj_set_style_bg_opa(st, LV_OPA_TRANSP, 0);
  lv_obj_add_flag(st, LV_OBJ_FLAG_CLICKABLE);
  lv_obj_add_event_cb(st, name_event, LV_EVENT_LONG_PRESSED, nullptr);
  lv_obj_set_style_radius(box(st, 0, 9, 12, 2, T_ACCENT), 1, 0);                                     // the mark
  lv_obj_t* nm = label(st, "CLAUDE CTRL", F_FINE, T_MUTED);
  lv_obj_set_style_text_letter_space(nm, 1, 0);
  lv_obj_set_pos(nm, 18, 3);
  lblState = label(st, "Ready", F_WORD, T_INK);        lv_obj_set_pos(lblState, 0, 20);
  lblTime  = label(st, "", F_MONO2, T_INK);
  lblFine  = label(st, "", F_FINE, T_MUTED);           lv_obj_set_pos(lblFine, 0, 46);
  lblKey   = label(st, "", F_MONO, T_MUTED);

  // --- the switch: a lozenge, as Flow Ctrl's page switch; the part that is on is a filled knob ---
  const int sx = tall ? M : M + 144 + G, sy = rowY(tall ? 1 : 0), sW = tall ? W : 144, in = 4,
            wApp = tall ? (sW - 2 * in) / 2 : 54;      // landscape: "Terminal" is the longer word, so it gets more
  segBox = box(scr, sx, sy, sW, H, T_SURFACE);
  lv_obj_set_style_radius(segBox, R_PILL, 0);
  lv_obj_set_style_border_width(segBox, 1, 0);
  segApp  = make_button(segBox, in - 1, in - 1, wApp, H - 2 * in, switch_event, (void*)(uintptr_t)TGT_APP);
  segTerm = make_button(segBox, in - 1 + wApp, in - 1, sW - 2 * in - wApp, H - 2 * in, switch_event, (void*)(uintptr_t)TGT_TERM);
  for (lv_obj_t* sg : { segApp, segTerm }) {
    lv_obj_set_style_radius(sg, R_PILL, 0);
    lv_obj_set_style_border_width(sg, 0, 0);
    lv_obj_set_style_border_width(sg, 0, LV_STATE_PRESSED);
  }
  lv_obj_center(label(segApp, "App", F_WORD, T_INK));
  lv_obj_center(label(segTerm, "Terminal", F_WORD, T_INK));

  // --- talk, full width; replaced by one line on how to pair until the board is paired ---
  const int ty = rowY(tall ? 2 : 1);
  btnTalk = make_button(scr, M, ty, W, H, talk_event);
  lv_obj_set_style_radius(btnTalk, R_PILL, 0);
  lv_obj_set_style_border_width(btnTalk, 2, 0);
  lblTalk = label(btnTalk, "Tap to talk", F_BIG, T_INK);
  lblTalkHint = label(btnTalk, "", F_FINE, T_MUTED, true);
  if (tall) stack(btnTalk, 4);
  else { lv_obj_align(lblTalk, LV_ALIGN_LEFT_MID, 24, 0); lv_obj_align(lblTalkHint, LV_ALIGN_RIGHT_MID, -24, 0); lv_obj_set_style_text_align(lblTalkHint, LV_TEXT_ALIGN_RIGHT, 0); }

  const int pp = tall ? 10 : 16;
  pairBox = box(scr, M, ty, W, H, T_GROUND);
  lv_obj_set_style_radius(pairBox, R_BTN, 0);
  lv_obj_set_style_border_width(pairBox, 1, 0);
  lv_obj_set_style_border_color(pairBox, C(T_RULE), 0);
  lblPair1 = label(pairBox, "", F_WORD, T_INK);        lv_obj_set_pos(lblPair1, pp, 7);
  lblPair2 = label(pairBox, "", F_FINE, T_MUTED);      lv_obj_set_pos(lblPair2, pp, 30);
  lv_obj_set_width(lblPair2, W - 2 * pp);
  lv_label_set_long_mode(lblPair2, LV_LABEL_LONG_WRAP);
  lv_obj_add_flag(pairBox, LV_OBJ_FLAG_HIDDEN);

  // --- bottom row: Stop, Send, Send now ---
  const int by = rowY(tall ? 3 : 2);
  btnStop = make_button(scr, M, by, H, H, stop_event);
  stack(btnStop);
  lblStop = label(btnStop, "Stop", F_WORD, T_INK);
  label(btnStop, "ESC", F_FINE, T_MUTED, true);
  btnSend = make_button(scr, M + H + G, by, W - 2 * H - 2 * G, H, send_event);
  stack(btnSend, tall ? 2 : 0);
  label(btnSend, "Send", tall ? F_WORD : F_BIG, T_INK);
  label(btnSend, SEND_KEY_NAME, F_FINE, T_MUTED, true);
  btnNow = make_button(scr, M + W - H, by, H, H, now_event);
  lv_obj_t* nl = label(btnNow, "Send\nnow", F_WORD, T_INK);
  lv_obj_set_style_text_align(nl, LV_TEXT_ALIGN_CENTER, 0);
  lv_obj_center(nl);

  render_state();
  if (splash) show_about(true);
}

static void set_rotation(uint8_t r) {
  rot = r;
  SCREEN_W = portrait() ? 240 : 320;
  SCREEN_H = portrait() ? 320 : 240;
  tft.setRotation(rot);
  touch.setRotation(rot);
  tMinX = 300; tMaxX = 3800; tMinY = 300; tMaxY = 3800;   // re-learn the touch range for the new axes
  if (disp) lv_display_set_resolution(disp, SCREEN_W, SCREEN_H);
}

// ---------------- housekeeping ----------------
static void ui_tick(lv_timer_t*) {
  const bool on = BleKbd::connected();
  if (on != wasConnected) {
    wasConnected = on;
    if (!on) cap = CAP_IDLE;                          // the keys are gone with the link; don't pretend
    if (on) flash("Connected", 1800); else flashWord = nullptr;
    render_state();
  }
  if (flashWord && millis() > flashUntil) { flashWord = nullptr; render_state(); }
  static uint8_t div = 0;
  if (++div % 5 == 0) render_state();                 // 250 ms: the timer, the pairing blink
  if (cap != CAP_IDLE) lv_display_trigger_activity(NULL);
}

// ---------------- arduino ----------------
void setup() {
  Serial.begin(115200);
  Serial.println("Claude Ctrl " CL_VERSION " (" HOST_NAME " build)");
  pinMode(LED_R, OUTPUT); pinMode(LED_G, OUTPUT); pinMode(LED_B, OUTPUT); led(false, false, false);

  uiPrefs.begin("claudectrl", false);
  rot = uiPrefs.getUChar("rot", PANEL_ROTATION);
  if (rot > 3) rot = PANEL_ROTATION;
  target = uiPrefs.getUChar("target", TGT_APP) == TGT_TERM ? TGT_TERM : TGT_APP;
  tft.init();
  set_rotation(rot);
  tft.setSwapBytes(true);
  tft.fillScreen(RGB565(T_GROUND));
  // Paint the badge straight to the panel before LVGL exists, so the first thing the glass shows is
  // the splash. LVGL redraws the same pixels moments later.
  {
    const int w = logo_woodwerd.header.w, h = logo_woodwerd.header.h, x0 = (SCREEN_W - w) / 2, y0 = portrait() ? 56 : 16;
    static uint16_t line[240];
    const uint8_t* a = (const uint8_t*)logo_woodwerd.data;
    for (int y = 0; y < h; y++) {
      for (int x = 0; x < w; x++) {
        const uint32_t v = a[y * w + x], bg = T_GROUND, fg = T_INK;
        const uint32_t r = (((bg >> 16) & 255) * (255 - v) + ((fg >> 16) & 255) * v) / 255;
        const uint32_t g = (((bg >> 8) & 255) * (255 - v) + ((fg >> 8) & 255) * v) / 255;
        const uint32_t b = ((bg & 255) * (255 - v) + (fg & 255) * v) / 255;
        line[x] = (uint16_t)(((r >> 3) << 11) | ((g >> 2) << 5) | (b >> 3));
      }
      tft.pushImage(x0, y0 + y, w, 1, line);
    }
  }
  ledcSetup(BL_CH, 5000, 8);
  ledcAttachPin(BL_PIN, BL_CH);
  ledcWrite(BL_CH, BL_FULL);

  touchSpi.begin(XPT_CLK, XPT_MISO, XPT_MOSI, XPT_CS);
  touch.begin(touchSpi);
  touch.setRotation(rot);

  lv_init();
  draw_buf = new uint8_t[DRAW_BUF_SIZE];
  disp = lv_display_create(SCREEN_W, SCREEN_H);
  lv_display_set_color_format(disp, LV_COLOR_FORMAT_RGB565);
  lv_display_set_flush_cb(disp, flush_cb);
  lv_display_set_buffers(disp, draw_buf, nullptr, DRAW_BUF_SIZE, LV_DISPLAY_RENDER_MODE_PARTIAL);

  lv_indev_t* indev = lv_indev_create();
  lv_indev_set_type(indev, LV_INDEV_TYPE_POINTER);
  lv_indev_set_read_cb(indev, touch_read);

  ui_build(true);
  lv_timer_handler();             // draw the full splash before the ~1 s of Bluetooth start-up
  BleKbd::begin(BLE_NAME);

  lv_timer_create(ui_tick, 50, nullptr);
  lastTick = millis();
}

void loop() {
  lv_tick_inc(millis() - lastTick);
  lastTick = millis();
  lv_timer_handler();
  BleKbd::tick();
  delay(5);
}
