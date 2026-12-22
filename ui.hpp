// Pine VNC • GPL-2.0-or-later
#pragma once
#include <gtk/gtk.h>
#include <glib-unix.h>
#include <string>
#include <vector>
#include <memory>
#include <algorithm>
#include <cstring>
#include <cstdlib>
#include <stdexcept>
#include <cstdint>
#include <cerrno>
#include <csignal>
#include <unistd.h>
#include <fcntl.h>
#include <sys/stat.h>
#include <sys/resource.h>
#include <limits.h>

using W = GtkWidget*;
using std::string;
using std::to_string;
static W win;
inline void style(W w,const char *s) {gtk_style_context_add_class(gtk_widget_get_style_context(w),s);}
inline void add(W box,W w,bool grow=false) {gtk_box_pack_start(GTK_BOX(box),w,grow,grow,0);}
inline W row(int gap=10) {return gtk_box_new(GTK_ORIENTATION_HORIZONTAL,gap);}
inline W col(int gap=6) {return gtk_box_new(GTK_ORIENTATION_VERTICAL,gap);}
inline W label(const string &t,const char *s="copy",int width=0) {
 W w=gtk_label_new(t.c_str()); gtk_label_set_xalign(GTK_LABEL(w),0); style(w,s);
 if(width){gtk_label_set_line_wrap(GTK_LABEL(w),true);gtk_label_set_line_wrap_mode(GTK_LABEL(w),PANGO_WRAP_WORD_CHAR);
 gtk_label_set_max_width_chars(GTK_LABEL(w),width);}
 return w;
}
inline W entry(const char *hint,int width=18) {
 W w=gtk_entry_new(); gtk_entry_set_placeholder_text(GTK_ENTRY(w),hint);
 gtk_entry_set_width_chars(GTK_ENTRY(w),width); gtk_entry_set_max_length(GTK_ENTRY(w),255); return w;
}
inline W field(W parent,const char *name,W w,bool grow=true) {
 W c=col(5); add(c,label(name,"field")); add(c,w); add(parent,c,grow); return c;
}
inline W spin(int val=5900) {
 W w=gtk_spin_button_new_with_range(1,65535,1);gtk_spin_button_set_value(GTK_SPIN_BUTTON(w),val);
 gtk_entry_set_width_chars(GTK_ENTRY(w),6);return w;
}
inline W btn(const string &t, GCallback cb, const char *s="soft") {
 W w=gtk_button_new_with_label(t.c_str()); style(w,s);g_signal_connect(w,"clicked",cb,nullptr);return w;
}
inline string trim(string t){auto p=t.find_first_not_of(" \t\r\n");return p==string::npos?"":t.substr(p,t.find_last_not_of(" \t\r\n")-p+1);}
inline string value(W w){return trim(gtk_entry_get_text(GTK_ENTRY(w)));}
inline void set(W w,const string &s){gtk_label_set_text(GTK_LABEL(w),s.c_str());}
inline void put(W w,const string &s){gtk_entry_set_text(GTK_ENTRY(w),s.c_str());}
inline bool active(W w){return gtk_toggle_button_get_active(GTK_TOGGLE_BUTTON(w));}
inline void enable(W w,bool yes){gtk_widget_set_sensitive(w,yes);}
inline void visible(W w,bool yes){gtk_widget_set_visible(w,yes);}
inline string path(const string &tail="") {return string(g_get_user_config_dir())+"/pine-vnc/"+tail;}
inline string pretty(const string& hex) {
 string out;
 for(size_t i=0;i<hex.size();i++){
  if(i && i%4==0) out+= i%32?" ":"\n";
  out+=g_ascii_toupper(hex[i]);
 }
 return out;
}
inline W form(const char *role,const char *desc) {
 W outer=col(0),band=row(15),lines=col(3);
 style(band,"band");
 W icon=gtk_image_new_from_icon_name(role[0]=='V'?"video-display-symbolic":"network-wired-symbolic",GTK_ICON_SIZE_DIALOG);
 gtk_image_set_pixel_size(GTK_IMAGE(icon),34);
 add(band,icon); add(lines,label(string("Pine VNC  ·  ")+role,"heading"));add(lines,label(desc,"sub"));
 add(band,lines,true);add(outer,band);
 return outer;
}
inline W body(W c) { W b=col(14);gtk_container_set_border_width(GTK_CONTAINER(b),22);add(c,b,true);return b; }
inline void start(int &argc,char **&argv,const char *title,const char* icon){
 umask(0077);
 struct rlimit lim{0,0};setrlimit(RLIMIT_CORE,&lim);
 signal(SIGPIPE,SIG_IGN);
 g_set_application_name(title); gtk_init(&argc,&argv);
 if(g_mkdir_with_parents(path().c_str(),0700)<0) g_warning("Cannot create user configuration directory");
 win=gtk_window_new(GTK_WINDOW_TOPLEVEL);
 gtk_window_set_title(GTK_WINDOW(win),title);gtk_window_set_icon_name(GTK_WINDOW(win),icon);
 gtk_window_set_position(GTK_WINDOW(win),GTK_WIN_POS_CENTER);
 gtk_window_set_resizable(GTK_WINDOW(win),FALSE);
 style(win,"pine");
 auto css=gtk_css_provider_new();
 gtk_css_provider_load_from_data(css,R"CSS(
.pine, .sheet {background:#f3f6f7; color:#152d36; font-family:Sans; font-size:10.5pt;}
.band {background:#102e34; color:#61e3bc; padding:20px 23px;}
.heading {color:#ffffff; font-size:15pt; font-weight:700;}
.sub {color:#a8cfcb; font-size:9.7pt;}
.field {color:#274149; font-size:9.8pt; font-weight:600;}
.copy {color:#1f4049;}
.hint {color:#47626b; font-size:9.4pt;}
.note {background:#e0eeeb; color:#164f49; padding:10px 12px; border-radius:7px; font-size:9.6pt;}
.finger {font-family:monospace; font-size:10pt; color:#103f42; background:#ddeadf; padding:10px; border-radius:6px;}
.pine entry, .pine combobox button, .pine spinbutton, .sheet entry {
 background:#ffffff; color:#163541; border:1px solid #c4d1d4; border-radius:7px; box-shadow:none; min-height:34px; caret-color:#136b5f;}
.pine entry:focus,.sheet entry:focus,.pine combobox button:focus {border-color:#09816d; box-shadow:0 0 0 1px #09816d;}
.pine entry:disabled {background:#e6edef; color:#697e84;}
.pine checkbutton {color:#203e46;}
.pine checkbutton:disabled {color:#6b8086;}
.soft,.primary,.stop,.tool {border:0; box-shadow:none; text-shadow:none; border-radius:7px; min-height:32px; padding:4px 14px; background:#dfe8eb; color:#183741; font-weight:600;}
.soft:hover {background:#cedee2;}
.primary {background:#00725e;color:white;}
.primary:hover {background:#005f51;}
.stop {background:#a6323b;color:white;}
.stop:hover{background:#8f2731;}
.tool {background:#23444a; color:#ecf6f5; font-size:9.6pt; min-height:26px; padding:3px 10px;}
.tool:hover {background:#34575d;}
.tool:checked {background:#117a69;}
.primary:disabled,.soft:disabled,.tool:disabled {opacity:0.5;}
.soft:focus,.primary:focus,.tool:focus,.stop:focus {box-shadow:inset 0 0 0 2px #65cdb2;}
.strip {padding:6px 8px; background:#102e34;}
.error {color:#a12d2d; font-size:9.7pt;}
.ok {color:#00624e; font-weight:600;}
)CSS",-1,nullptr);
 gtk_style_context_add_provider_for_screen(gdk_screen_get_default(),GTK_STYLE_PROVIDER(css),GTK_STYLE_PROVIDER_PRIORITY_APPLICATION);
 g_object_unref(css);
}
inline W sheet(const char *title,const char *accept) {
 W d=gtk_dialog_new_with_buttons(title,GTK_WINDOW(win),GtkDialogFlags(GTK_DIALOG_MODAL|GTK_DIALOG_DESTROY_WITH_PARENT),
 "_Cancel",GTK_RESPONSE_CANCEL,accept,GTK_RESPONSE_OK,nullptr);
 gtk_window_set_resizable(GTK_WINDOW(d),false); style(d,"sheet");
 gtk_container_set_border_width(GTK_CONTAINER(gtk_dialog_get_content_area(GTK_DIALOG(d))),18);
 gtk_box_set_spacing(GTK_BOX(gtk_dialog_get_content_area(GTK_DIALOG(d))),10);
 style(gtk_dialog_get_widget_for_response(GTK_DIALOG(d),GTK_RESPONSE_OK),"primary");
 return d;
}
inline void alert(const string &title,const string &msg){
 W d=gtk_message_dialog_new(GTK_WINDOW(win),GTK_DIALOG_MODAL,GTK_MESSAGE_WARNING,GTK_BUTTONS_CLOSE,"%s",title.c_str());
 gtk_message_dialog_format_secondary_text(GTK_MESSAGE_DIALOG(d),"%s",msg.c_str());
 gtk_dialog_run(GTK_DIALOG(d));gtk_widget_destroy(d);
}
inline string binaryDir() {
 char b[PATH_MAX+1]; auto n=readlink("/proc/self/exe",b,PATH_MAX);
 if(n<=0) throw std::runtime_error("Cannot locate installed application");
 string file(b,n); return file.substr(0,file.rfind('/'));
}
