// Pine VNC Viewer | GPL-2.0-or-later
#include "ui.hpp"
#include "fit.hpp"
#include <list>
#include <rfb/CConnection.h>
#include <rfb/CSecurity.h>
#include <rfb/CMsgWriter.h>
#include <rfb/PixelBuffer.h>
#include <rfb/Exception.h>
#include <rfb/encodings.h>
#include <network/TcpSocket.h>
#include <rdr/FdInStream.h>
#include <rdr/FdOutStream.h>
#include <core/Timer.h>
#include <netinet/tcp.h>
#include <arpa/inet.h>
#include <functional>

namespace {
W host,port,mode,domain,user,authFields,hostLine,info,feedback,go,progress,viewCheck,fitHint;
W screen=nullptr,canvas,fitBtn,viewBtn,bar,statLabel,scroller,cad,fullBtn;
bool full=false,busy=false,processing=false,seenFrame=false;
guint io=0,idle=0,tick=0;
gint64 deadline=0;
int buttonMask=0,lastX=0,lastY=0;
string addr,identity,target;
int number,loginKind;
GCancellable* pending=nullptr;
std::unique_ptr<network::TcpSocket> linkSocket;
inline string hash(const string &s){
 auto p=g_compute_checksum_for_string(G_CHECKSUM_SHA256,s.c_str(),s.size());string r(p);g_free(p);return r;
}
string principal(const string &d,const string &u){
 if(u.empty()) throw std::runtime_error("Enter a domain user or a local username.");
 if(!d.empty() && (u.find_first_of("@\\")!=string::npos || d.find_first_of("@\\")!=string::npos))
  throw std::runtime_error("Use a separate domain with a short username, or leave Domain blank for a full login.");
 string login=d.empty()?u:d+"\\"+u;
 if(login.size()>255) throw std::runtime_error("The account name exceeds 255 bytes.");
 return login;
}
string endpoint(string address,int portNo){
 return (address.find(':')==string::npos?address:"["+address+"]")+"::"+to_string(portNo);
}
bool validHost(const string &s){
 if(s.empty()||s.size()>253||s[0]=='-')return false;
 in6_addr ip6;
 if(s.find(':')!=string::npos) return inet_pton(AF_INET6,s.c_str(),&ip6)==1;
 return std::all_of(s.begin(),s.end(),[](char c){return g_ascii_isalnum(c)||c=='.'||c=='-'||c=='_';});
}
void removeSource(guint &id){if(id){g_source_remove(id);id=0;}}
void armTimeout(){deadline=g_get_monotonic_time()+60000000;}
void newScreen();
void finish(const string &reason);
void sizeView();
void onData();
void watch();
void refreshStatus();
struct Session final:rfb::CConnection {
 bool drawing=false;
 int w=0,h=0;
 string pinFile,pendingPin;
 rfb::PixelFormat format{32,24,false,true,255,255,255,16,8,0};
 Session(){
  std::list<uint32_t> types={rfb::secTypeRA256,rfb::secTypeRA2};
  if(loginKind==1) types={rfb::secTypeVncAuth};
  security.SetSecTypes(types);
  supportsDesktopResize=true; // only receive server-side dimension notices
  supportsLocalCursor=true;
  setServerName(addr.c_str()); setShared(true);setCompressLevel(2);setQualityLevel(8);
  setStreams(&linkSocket->inStream(),&linkSocket->outStream());
  initialiseProtocol();
 }
 int protocol()const{return csecurity?csecurity->getType():0;}
 bool showMsgBox(rfb::MsgBoxFlags,const char *title,const char *text) override{
  string detail=text;
  const auto pos=detail.find("\nSHA256=");
  if(string(title)!="Server key fingerprint"||pos==string::npos) return false;
  auto digest=detail.substr(pos+8);
  if(digest.size()!=64) throw std::runtime_error("The server supplied an invalid identity.");
  auto fpAt=detail.find("Fingerprint: ");
  string shortFp=fpAt==string::npos?"":detail.substr(fpAt+13,23);
  pinFile=path("host-"+hash(target));
  gchar *old=nullptr;
  if(g_file_get_contents(pinFile.c_str(),&old,nullptr,nullptr)){
    bool same=digest==old; g_free(old);
    if(!same) throw std::runtime_error("Server key changed. No password sent. Verify the PC with your administrator before resetting its saved key.");
    return true;
  }
  if(g_file_test(pinFile.c_str(),G_FILE_TEST_EXISTS)) throw std::runtime_error("Could not read the saved server key.");
  W d=sheet("Verify server","_Trust key"), b=gtk_dialog_get_content_area(GTK_DIALOG(d));
  add(b,label(addr+"  ·  TCP "+to_string(number),"field",46));
  add(b,label("Compare this SHA-256 fingerprint with the one on the server or ask its administrator to verify it.","copy",46));
  W k=label(pretty(digest),"finger");gtk_label_set_selectable(GTK_LABEL(k),true);add(b,k);
  add(b,label("RFB fingerprint   "+shortFp,"hint"));
  add(b,label("The key is saved after a successful login. A change will block the connection.","hint",46));
  gtk_widget_show_all(d); bool yes=gtk_dialog_run(GTK_DIALOG(d))==GTK_RESPONSE_OK;gtk_widget_destroy(d);
  if(yes) pendingPin=digest;
  armTimeout();return yes;
 }
 void getUserPasswd(bool,std::string *name,std::string *pass) override{
  const bool encrypted=protocol()==rfb::secTypeRA256||protocol()==rfb::secTypeRA2;
  if(loginKind==0 && (!name||!encrypted))
    throw std::runtime_error("This port did not offer encrypted account login. For a RealVNC-only host, use the Classic option.");
  if(loginKind!=0 && name)throw std::runtime_error("The server requires an account. Choose Domain / system and enter the login.");
  if(!encrypted && loginKind!=1)throw std::runtime_error("Unencrypted login blocked.");
  if(name)*name=identity;
  W d=sheet("Sign in","_Sign in"),b=gtk_dialog_get_content_area(GTK_DIALOG(d));
  add(b,label(addr+"  ·  TCP "+to_string(number),"field",46));
  if(name)add(b,label(identity,"copy",46));
  if(encrypted)add(b,label(protocol()==rfb::secTypeRA256?"Encrypted connection  ·  RA2-256":"Encrypted connection  ·  RA2","ok"));
  else add(b,label("Classic VNC does not encrypt the desktop. Use only a dedicated VNC password on a trusted network. Only the first 8 bytes count.","error",45));
  W p=entry("",30); gtk_entry_set_visibility(GTK_ENTRY(p),false);
  gtk_entry_set_input_purpose(GTK_ENTRY(p),GTK_INPUT_PURPOSE_PASSWORD);
  gtk_entry_set_activates_default(GTK_ENTRY(p),true);
  field(b,name?"Account password":"VNC password",p,false);
  gtk_dialog_set_default_response(GTK_DIALOG(d),GTK_RESPONSE_OK);
  gtk_widget_show_all(d);gtk_widget_grab_focus(p);
  auto result=gtk_dialog_run(GTK_DIALOG(d));
  if(result==GTK_RESPONSE_OK)*pass=gtk_entry_get_text(GTK_ENTRY(p));
  put(p,"");gtk_widget_destroy(d);armTimeout();
  if(result!=GTK_RESPONSE_OK)throw rfb::auth_cancelled();
  if(pass->empty()||pass->size()>255)throw std::runtime_error("Provide a password between 1 and 255 bytes.");
 }
 void bell() override {if(screen)gtk_widget_error_bell(screen);}
 void setCursor(int cw,int ch,const core::Point& hot,const uint8_t* data) override{
  if(!screen||!gtk_widget_get_realized(canvas))return;
  GdkWindow* wd=gtk_widget_get_window(canvas);auto display=gdk_window_get_display(wd);
  if(cw<1||ch<1||cw>256||ch>256||hot.x<0||hot.y<0||hot.x>=cw||hot.y>=ch){gdk_window_set_cursor(wd,nullptr);return;}
  auto pb=gdk_pixbuf_new_from_data(data,GDK_COLORSPACE_RGB,true,8,cw,ch,cw*4,nullptr,nullptr);
  auto cursor=gdk_cursor_new_from_pixbuf(display,pb,hot.x,hot.y);
  if(cursor){gdk_window_set_cursor(wd,cursor);g_object_unref(cursor);}g_object_unref(pb);
 }
 void initDone() override{
  if(!pendingPin.empty()){
    if(!g_file_set_contents_full(pinFile.c_str(),pendingPin.c_str(),pendingPin.size(),G_FILE_SET_CONTENTS_CONSISTENT,0600,nullptr))
      throw std::runtime_error("Cannot save the server key in your configuration directory.");
    pendingPin.clear();
  }
  setPF(format);resizeFramebuffer();deadline=0;newScreen();
 }
 void resizeFramebuffer() override{
  int nw=server.width(),nh=server.height();
  if(nw<1 || nh<1 || nw>16384 || nh>16384 || (int64_t)nw*nh>36000000)
   throw std::runtime_error("Display is larger than the 36 megapixel safety limit.");
  auto fb=std::make_unique<rfb::ManagedPixelBuffer>(format,nw,nh);
  int stride; auto p=fb->getBufferRW(fb->getRect(),&stride);
  memset(p,0,(size_t)stride*nh*4);fb->commitBufferRW(fb->getRect());
  setFramebuffer(fb.release());w=nw;h=nh;
  if(screen)sizeView();
 }
 void framebufferUpdateStart() override{drawing=true;CConnection::framebufferUpdateStart();}
 void framebufferUpdateEnd() override{
  CConnection::framebufferUpdateEnd();drawing=false;
  if(!seenFrame){seenFrame=true;refreshStatus();}
  if(screen)gtk_widget_queue_draw(canvas);
 }
 Fit layout(){return Fit(w,h,gtk_widget_get_allocated_width(canvas),gtk_widget_get_allocated_height(canvas),active(fitBtn));}
 void paint(cairo_t* cr){
  cairo_set_source_rgb(cr,0.025,0.045,0.060); cairo_paint(cr);
  if(!getFramebuffer())return;
  if(drawing)flushForPaint();
  int stride; auto f=layout();auto fb=getFramebuffer();auto data=fb->getBuffer(fb->getRect(),&stride);
  auto surf=cairo_image_surface_create_for_data(const_cast<uint8_t*>(data),CAIRO_FORMAT_RGB24,w,h,stride*4);
  cairo_save(cr);cairo_translate(cr,f.x,f.y);cairo_scale(cr,f.scale,f.scale);
  cairo_rectangle(cr,0,0,w,h);cairo_clip(cr);cairo_set_source_surface(cr,surf,0,0);
  cairo_pattern_set_filter(cairo_get_source(cr),f.scale==1?CAIRO_FILTER_NEAREST:CAIRO_FILTER_BILINEAR);
  cairo_pattern_set_extend(cairo_get_source(cr),CAIRO_EXTEND_PAD);
  cairo_paint(cr);cairo_restore(cr);cairo_surface_destroy(surf);
 }
};
std::unique_ptr<Session> session;
void refreshStatus(){
 if(!screen||!session)return;
 auto &s=*session; auto f=s.layout();
 string proto=s.protocol()==rfb::secTypeRA256?"RA2-256":(s.protocol()==rfb::secTypeRA2?"RA2":"Unencrypted");
 set(statLabel,addr+"   ·   "+proto+"   ·   "+to_string(s.w)+" × "+to_string(s.h)+"   ·   "+
 (seenFrame?to_string(int(std::round(f.scale*100)))+"%":"Waiting for image"));
}
void sizeView(){
 if(!screen||!session)return;
 bool fit=active(fitBtn); auto policy=fit?GTK_POLICY_NEVER:GTK_POLICY_AUTOMATIC;
 gtk_scrolled_window_set_policy(GTK_SCROLLED_WINDOW(scroller),policy,policy);
 gtk_widget_set_size_request(canvas,fit?1:session->w,fit?1:session->h);
 gtk_widget_queue_draw(canvas);gtk_widget_grab_focus(canvas);refreshStatus();
}
void fullscreen(){
 full=!full;
 if(full)gtk_window_fullscreen(GTK_WINDOW(screen));else gtk_window_unfullscreen(GTK_WINDOW(screen));
 gtk_button_set_label(GTK_BUTTON(fullBtn),full?"Exit  F11":"Full  F11");
 gtk_widget_grab_focus(canvas);
}
void input(const std::function<void(Session&)> &fn,bool force=false){
 if(!screen||!session||(!force&&active(viewBtn)))return;
 try{fn(*session);session->getOutStream()->flush();watch();}
 catch(const std::exception &e){finish(e.what());}
}
void releaseInput(){
 input([](auto &s){s.releaseAllKeys();if(buttonMask)s.writer()->writePointerEvent({lastX,lastY},0);},true);buttonMask=0;
}
gboolean pointer(W,GdkEvent *e,gpointer){
 if(!session||active(viewBtn))return true;
 double x,y;if(!gdk_event_get_coords(e,&x,&y))return false;
 int a,b,mask=buttonMask;
 if(!session->layout().point(x,y,a,b,mask!=0))return true;
 if(e->type==GDK_BUTTON_PRESS||e->type==GDK_BUTTON_RELEASE){
  int k=e->button.button;
  if(k<1||k>3)return true;
  if(e->type==GDK_BUTTON_PRESS){gtk_widget_grab_focus(canvas);mask|=1<<(k-1);}
  else mask &=~(1<<(k-1));
 }
 int wheel=0;
 if(e->type==GDK_SCROLL){
  switch(e->scroll.direction){case GDK_SCROLL_UP:wheel=8;break;case GDK_SCROLL_DOWN:wheel=16;break;
  case GDK_SCROLL_LEFT:wheel=32;break;case GDK_SCROLL_RIGHT:wheel=64;break;default:return true;}
 }
 buttonMask=mask;lastX=a;lastY=b;
 input([&](auto &s){if(wheel)s.writer()->writePointerEvent({a,b},mask|wheel);
  s.writer()->writePointerEvent({a,b},mask);});return true;
}
gboolean keys(W,GdkEventKey *e,gpointer){
 bool down=e->type==GDK_KEY_PRESS;
 if(e->keyval==GDK_KEY_F11){if(down)fullscreen();return true;}
 if(!gtk_widget_has_focus(canvas))return false;
 if(e->keyval==GDK_KEY_VoidSymbol)return true;
 input([&](auto &s){if(down)s.sendKeyPress(e->hardware_keycode,0,e->keyval);else s.sendKeyRelease(e->hardware_keycode);});return true;
}
void newScreen(){
 screen=gtk_window_new(GTK_WINDOW_TOPLEVEL);full=false;seenFrame=false;
 gtk_window_set_title(GTK_WINDOW(screen),(addr+" — Pine VNC").c_str());
 gtk_window_set_icon_name(GTK_WINDOW(screen),"pine-vnc-viewer");
 gtk_window_set_default_size(GTK_WINDOW(screen),1000,650);
 W outer=col(0);gtk_container_add(GTK_CONTAINER(screen),outer);
 bar=row(6);style(bar,"strip");add(outer,bar);
 statLabel=label("Connecting","sub");gtk_label_set_ellipsize(GTK_LABEL(statLabel),PANGO_ELLIPSIZE_MIDDLE);
 gtk_widget_set_size_request(statLabel,80,-1);add(bar,statLabel,true);
 auto toggle=[](const char *name,bool enabled){
  W w=gtk_toggle_button_new_with_label(name);style(w,"tool");gtk_toggle_button_set_active(GTK_TOGGLE_BUTTON(w),enabled);add(bar,w);return w;};
 fitBtn=toggle("Fit",true);viewBtn=toggle("View only",active(viewCheck));
 gtk_widget_set_tooltip_text(fitBtn,"Shrink to fit or use 1:1 pixels. The remote display stays unchanged.");
 cad=btn("Ctrl Alt Del",G_CALLBACK(+[](W,gpointer){
  input([](auto &s){s.releaseAllKeys();s.sendKeyPress(1001,0,GDK_KEY_Control_L);s.sendKeyPress(1002,0,GDK_KEY_Alt_L);
   s.sendKeyPress(1003,0,GDK_KEY_Delete);s.sendKeyRelease(1003);s.sendKeyRelease(1002);s.sendKeyRelease(1001);});
  if(screen)gtk_widget_grab_focus(canvas);}),"tool");
 enable(cad,!active(viewBtn));add(bar,cad);
 fullBtn=btn("Full  F11",G_CALLBACK(+[](W,gpointer){fullscreen();}),"tool");add(bar,fullBtn);
 add(bar,btn("Disconnect",G_CALLBACK(+[](W,gpointer){finish("");}),"tool"));
 scroller=gtk_scrolled_window_new(nullptr,nullptr);add(outer,scroller,true);
 gtk_scrolled_window_set_policy(GTK_SCROLLED_WINDOW(scroller),GTK_POLICY_NEVER,GTK_POLICY_NEVER);
 canvas=gtk_drawing_area_new();gtk_widget_set_can_focus(canvas,true);
 gtk_widget_add_events(canvas,GDK_BUTTON_PRESS_MASK|GDK_BUTTON_RELEASE_MASK|GDK_POINTER_MOTION_MASK|GDK_SCROLL_MASK|GDK_FOCUS_CHANGE_MASK);
 gtk_container_add(GTK_CONTAINER(scroller),canvas);
 for(auto ev:{"motion-notify-event","button-press-event","button-release-event","scroll-event"})g_signal_connect(canvas,ev,G_CALLBACK(pointer),nullptr);
 g_signal_connect(canvas,"draw",G_CALLBACK(+[](W,cairo_t *cr,gpointer)->gboolean{
  try{if(session)session->paint(cr);}catch(...){if(linkSocket)linkSocket->shutdown();}return true;}),nullptr);
 g_signal_connect(canvas,"size-allocate",G_CALLBACK(+[](W,GtkAllocation*,gpointer){refreshStatus();}),nullptr);
 g_signal_connect(canvas,"focus-out-event",G_CALLBACK(+[](W,GdkEvent*,gpointer)->gboolean{releaseInput();return false;}),nullptr);
 g_signal_connect(fitBtn,"toggled",G_CALLBACK(+[](W,gpointer){sizeView();}),nullptr);
 g_signal_connect(viewBtn,"toggled",G_CALLBACK(+[](W,gpointer){releaseInput();if(screen){enable(cad,!active(viewBtn));gtk_widget_grab_focus(canvas);}}),nullptr);
 for(auto keyEv:{"key-press-event","key-release-event"})g_signal_connect(screen,keyEv,G_CALLBACK(keys),nullptr);
 g_signal_connect(screen,"delete-event",G_CALLBACK(+[](W,GdkEvent*,gpointer)->gboolean{finish("");return true;}),nullptr);
 gtk_widget_hide(win);gtk_widget_show_all(screen);sizeView();
}
void markBusy(bool yes){
 busy=yes;
 for(auto w:{hostLine,authFields,mode,viewCheck})enable(w,!yes);
 gtk_button_set_label(GTK_BUTTON(go),yes?"Cancel":"Connect");
 visible(progress,yes);if(yes)gtk_spinner_start(GTK_SPINNER(progress));else gtk_spinner_stop(GTK_SPINNER(progress));
}
void showError(const string &msg){
 gchar *fixed=g_utf8_make_valid(msg.substr(0,500).c_str(),-1);set(feedback,fixed);g_free(fixed);visible(feedback,!msg.empty());
}
void finish(const string &reason){
 removeSource(io);removeSource(idle);removeSource(tick);deadline=0;
 if(pending){g_cancellable_cancel(pending);g_clear_object(&pending);}
 if(screen){auto closing=screen;screen=nullptr;gtk_widget_destroy(closing);}
 session.reset();linkSocket.reset();buttonMask=0;markBusy(false);
 gtk_widget_show(win);gtk_window_present(GTK_WINDOW(win));showError(reason);
}
void onData(){
 processing=true; removeSource(io);removeSource(idle);
 try{
  session->getOutStream()->flush();
  auto stop=g_get_monotonic_time()+8000;
  while(session->processMsg()){
   if(g_get_monotonic_time()>stop){
    idle=g_idle_add(+[](gpointer)->gboolean{idle=0;onData();return G_SOURCE_REMOVE;},nullptr);break;
   }
  }
  session->getOutStream()->flush();
  watch();
 }catch(const rfb::auth_cancelled&){finish("");}
 catch(const std::exception &e){
  string message=e.what();
  if(message.find("No matching security")!=string::npos)
   message=loginKind==0?"No compatible encrypted login (RA2 or RA2-256). If this PC uses RealVNC System Authentication, try RealVNC Classic. No password was sent.":
   "The selected security mode is unavailable. Verify the PC’s login method or use RealVNC Classic.";
  else if(!screen && message.find("End of stream")!=string::npos)
   message="Connection closed during setup. Check the server’s security policy and your access.";
  finish(message);
 }
 processing=false;
}
void watch(){
 if(!session||idle)return;
 removeSource(io);
 int cond=G_IO_IN|G_IO_HUP|G_IO_ERR|G_IO_NVAL;
 if(linkSocket->outStream().hasBufferedData())cond|=G_IO_OUT;
 io=g_unix_fd_add(linkSocket->getFd(),GIOCondition(cond),+[](gint,GIOCondition,gpointer)->gboolean{
   io=0;onData();return G_SOURCE_REMOVE;},nullptr);
}
void connected(GObject *obj,GAsyncResult *res,gpointer data){
 auto token=G_CANCELLABLE(data);
 GError *err=nullptr;
 auto c=g_socket_client_connect_to_host_finish(G_SOCKET_CLIENT(obj),res,&err);
 bool valid=pending==token;g_object_unref(token);
 if(!valid){if(c)g_object_unref(c);g_clear_error(&err);return;}
 g_clear_object(&pending);
 if(!c){string msg=err?err->message:"Could not connect.";g_clear_error(&err);finish(msg);return;}
 int fd=fcntl(g_socket_get_fd(g_socket_connection_get_socket(c)),F_DUPFD_CLOEXEC,3);
 g_object_unref(c);
 if(fd<0||fd>=FD_SETSIZE){if(fd>=0)::close(fd);finish("No usable file descriptor.");return;}
 try{
  int flag=1;setsockopt(fd,IPPROTO_TCP,TCP_NODELAY,&flag,sizeof(flag));
  linkSocket=std::make_unique<network::TcpSocket>(fd);
  session=std::make_unique<Session>();
  armTimeout();watch();
  tick=g_timeout_add(100,+[](gpointer)->gboolean{
    if(processing)return G_SOURCE_CONTINUE;
    if(deadline&&g_get_monotonic_time()>deadline){tick=0;finish("Login timed out. Check the server and try again.");return G_SOURCE_REMOVE;}
    try{core::Timer::checkTimeouts();}catch(const std::exception &e){tick=0;finish(e.what());return G_SOURCE_REMOVE;}
    return G_SOURCE_CONTINUE;},nullptr);
 }catch(const std::exception &e){finish(e.what());}
}
void realvnc(){
 // The vendor's registered handler takes a direct address only. Keep all
 // authentication in that application and show its name before launch.
 GAppInfo *app=g_app_info_get_default_for_uri_scheme("com.realvnc.vncviewer.connect");
 if(!app){showError("No RealVNC link handler found. Install the official viewer or select the Classic executable option.");return;}
 W d=sheet("Open installed viewer","_Open viewer"),b=gtk_dialog_get_content_area(GTK_DIALOG(d));
 add(b,label(g_app_info_get_display_name(app),"field",45));
 add(b,label("Continue only if this is the official RealVNC app. It handles the connection, passwords and scaling.","copy",45));
 string uri="com.realvnc.vncviewer.connect://"+(addr.find(':')==string::npos?addr:"["+addr+"]")+":"+to_string(number);
 add(b,label(uri,"hint",45));gtk_widget_show_all(d);
 auto result=gtk_dialog_run(GTK_DIALOG(d));gtk_widget_destroy(d);
 if(result==GTK_RESPONSE_OK){
  GList one{uri.data(),nullptr,nullptr};GError *err=nullptr;
  if(!g_app_info_launch_uris(app,&one,nullptr,&err)){showError(err->message);g_clear_error(&err);}
 }
 g_object_unref(app);
}
void classic(){
 W d=gtk_file_chooser_dialog_new("Select the official RealVNC Classic v7 executable",GTK_WINDOW(win),
 GTK_FILE_CHOOSER_ACTION_OPEN,"_Cancel",GTK_RESPONSE_CANCEL,"_Open viewer",GTK_RESPONSE_ACCEPT,nullptr);
 gtk_file_chooser_set_current_folder(GTK_FILE_CHOOSER(d),"/usr/bin");
 if(gtk_dialog_run(GTK_DIALOG(d))!=GTK_RESPONSE_ACCEPT){gtk_widget_destroy(d);return;}
 gchar *pathBin=gtk_file_chooser_get_filename(GTK_FILE_CHOOSER(d));gtk_widget_destroy(d);
 if(!pathBin||!g_file_test(pathBin,G_FILE_TEST_IS_REGULAR)||!g_file_test(pathBin,G_FILE_TEST_IS_EXECUTABLE)){g_free(pathBin);showError("Choose the official executable file.");return;}
 const char *argv[]={pathBin,"-Scaling=AspectFit",target.c_str(),nullptr};
 GError *err=nullptr;
 if(!g_spawn_async(nullptr,const_cast<gchar**>(argv),nullptr,G_SPAWN_DEFAULT,nullptr,nullptr,nullptr,&err)){
  showError(err->message);g_clear_error(&err);
 }
 g_free(pathBin);
}
void connectNow(W,gpointer){
 if(busy){if(!processing)finish("");return;}
 showError("");
 addr=value(host);number=gtk_spin_button_get_value_as_int(GTK_SPIN_BUTTON(port));loginKind=gtk_combo_box_get_active(GTK_COMBO_BOX(mode));
 if(!validHost(addr)){showError("Enter a hostname or IP address, with the port in its own field.");return;}
 target=endpoint(addr,number);
 if(loginKind==3){realvnc();return;}
 if(loginKind==4){classic();return;}
 try{identity=loginKind==0?principal(value(domain),value(user)):"";}
 catch(const std::exception&e){showError(e.what());return;}
 markBusy(true);pending=g_cancellable_new();
 GSocketClient* c=g_socket_client_new();g_socket_client_set_enable_proxy(c,FALSE);g_socket_client_set_timeout(c,9);
 string serverName=addr.find(':')==string::npos?addr:"["+addr+"]";
 g_socket_client_connect_to_host_async(c,serverName.c_str(),number,pending,connected,g_object_ref(pending));g_object_unref(c);
}
void modeChange(W,gpointer){
 int id=gtk_combo_box_get_active(GTK_COMBO_BOX(mode));visible(authFields,id==0);visible(viewCheck,id<3);showError("");
 const char *notes[]={
 "Encrypted account login. Use a short name with a domain, or leave Domain blank for a local name or user@domain.",
 "Legacy VNC leaves the desktop unencrypted. Use a dedicated VNC password only on a trusted network.",
 "Requires an encrypted RA2 password login. The desktop stays encrypted for the entire session.",
 "For Windows RealVNC System Authentication. Open the installed RealVNC app and sign in there as DOMAIN\\user. Only the address is passed.",
 "Choose your licensed RealVNC Classic v7 executable on the next screen. Enter DOMAIN\\user and your password in that app. Pine passes only the address and local scaling option."};
 set(fitHint,id>=3?"External viewer":"Fit to window   ·   F11 for full screen");
 set(info,notes[id]);gtk_button_set_label(GTK_BUTTON(go),id==4?"Choose viewer…":id==3?"Open RealVNC":"Connect");
}
void activateEntry(W,gpointer){if(!busy)connectNow(nullptr,nullptr);}
} // namespace
int main(int argc,char **argv){
 if(argc==2 && string(argv[1])=="--version"){g_print("Pine VNC Viewer 1.0.0 - TigerVNC core 1.16.2\n");return 0;}
 start(argc,argv,"Pine VNC Viewer","pine-vnc-viewer");
 W outer=form("Viewer","Connect to a remote desktop on your network");
 gtk_container_add(GTK_CONTAINER(win),outer); W root=body(outer);
 hostLine=row();add(root,hostLine);host=entry("Hostname or IP address",26);port=spin();field(hostLine,"Computer",host);field(hostLine,"Port",port,false);
 mode=gtk_combo_box_text_new();
 for(auto m:{"Domain / system  ·  encrypted","VNC password  ·  legacy","VNC password  ·  encrypted","RealVNC  ·  installed app","RealVNC Classic v7  ·  choose executable"})gtk_combo_box_text_append_text(GTK_COMBO_BOX_TEXT(mode),m);
 field(root,"Sign-in method",mode,false);
 authFields=row();add(root,authFields);domain=entry("Optional",13);user=entry("Username",20);
 field(authFields,"Domain",domain);field(authFields,"Account",user);
 info=label("","note",49);add(root,info);
 viewCheck=gtk_check_button_new_with_label("View only");add(root,viewCheck);
 feedback=label("","error",52);add(root,feedback);
 W actions=row();add(root,actions);progress=gtk_spinner_new();add(actions,progress);
 fitHint=label("Fit to window   ·   F11 for full screen","hint");add(actions,fitHint,true);
 go=btn("Connect",G_CALLBACK(connectNow),"primary");add(actions,go);
 for(auto w:{host,user,domain})g_signal_connect(w,"activate",G_CALLBACK(activateEntry),nullptr);
 g_signal_connect(mode,"changed",G_CALLBACK(modeChange),nullptr);
 g_signal_connect(win,"destroy",G_CALLBACK(gtk_main_quit),nullptr);
 gtk_widget_show_all(win);visible(progress,false);
 gtk_combo_box_set_active(GTK_COMBO_BOX(mode),0);gtk_widget_grab_focus(host);
 if(argc>=2)put(host,argv[1]);
 if(argc>=3)gtk_spin_button_set_value(GTK_SPIN_BUTTON(port),atoi(argv[2]));
 gtk_main();session.reset();linkSocket.reset();return 0;
}
