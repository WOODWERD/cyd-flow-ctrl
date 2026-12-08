// Claude Ctrl in the simulator: one picture of every state, landscape (c_) and portrait (cp_).
uint32_t g_ms = 0;
int g_ldr = 300;
uint16_t g_fb[320*320];
int g_w = 320, g_h = 240, g_prefRot = -1;
extern bool g_conn, g_repair;
#include "claude_ctrl.cpp"
static void run(int ms){ for(int t=0;t<ms;t+=10){ g_ms+=10; lv_tick_inc(10); lv_timer_handler(); } }
static void dump(const char* name){
  FILE* f=fopen(name,"wb"); fprintf(f,"P6\n%d %d\n255\n", g_w, g_h);
  for(int i=0;i<g_w*g_h;i++){ uint16_t c=g_fb[i]; unsigned char rgb[3]={(unsigned char)(((c>>11)&31)*255/31),(unsigned char)(((c>>5)&63)*255/63),(unsigned char)((c&31)*255/31)}; fwrite(rgb,1,3,f);} fclose(f);
}
static void tour(const char* pre){
  char n[64];
  #define D(x) (snprintf(n,sizeof n,"%s%s.ppm",pre,x), dump(n))
  target=TGT_APP; cap=CAP_IDLE; flashWord=nullptr; render_state(); run(4000); D("1_ready_app");
  cap=CAP_APP_LISTEN; capStart=g_ms-14000; render_state(); run(300); D("2_listening_app");
  cap=CAP_IDLE; flash("Sent"); render_state(); run(200); D("2b_sent");
  run(2000); target=TGT_TERM; render_state(); run(300); D("3_ready_terminal");
  cap=CAP_TERM_HOLD; capStart=g_ms-6000; render_state(); run(300); D("4_holding_terminal");
  cap=CAP_IDLE; target=TGT_APP; g_conn=false; run(1000); D("5_not_paired");
  g_conn=true; run(2500); show_about(false); run(300); D("6_about");
  overlay_close(nullptr); run(200);
}
int main(){
  setup(); run(600); dump("c_0_splash.ppm");
  tour("c_");
  lv_async_call(rotate_async, (void*)(uintptr_t)0); run(300);
  tour("cp_");
  printf("saved rot=%d target=%d, screen %dx%d\n", g_prefRot, g_prefOther, SCREEN_W, SCREEN_H);
  return 0;
}
