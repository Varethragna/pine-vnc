// Pine VNC Server | GPL-2.0-or-later
#include "ui.hpp"
#include <sys/prctl.h>
#include <sys/wait.h>
#include <arpa/inet.h>
#include <ifaddrs.h>
#include <net/if.h>
#include <pwd.h>
#include <openssl/pem.h>
#include <openssl/core_names.h>
namespace {
W options,network,port,account,readonlySwitch,button,feedback,finger,status;
bool wayland=false,stopping=false;
GPid helper=0;
guint guard=0,childOutput=0;
string address,details;
using Error=std::runtime_error;
using Key=std::unique_ptr<EVP_PKEY,decltype(&EVP_PKEY_free)>;
Key readKey(){
 auto p=path("server.pem");
 int fd=open(p.c_str(),O_RDONLY|O_NOFOLLOW|O_CLOEXEC|O_NONBLOCK);
 if(fd<0&&errno==ENOENT){
  Key k(EVP_PKEY_Q_keygen(nullptr,nullptr,"RSA",size_t(3072)),EVP_PKEY_free);
  if(!k)throw Error("Key generation failed.");
  int f=open(p.c_str(),O_WRONLY|O_CREAT|O_EXCL|O_NOFOLLOW|O_CLOEXEC,0600);
  if(f<0)throw Error("Cannot create the server key in your configuration directory.");
  FILE *out=fdopen(f,"w");
  bool ok=out&&PEM_write_PrivateKey(out,k.get(),nullptr,nullptr,0,nullptr,nullptr)==1;
  if(out){if(fclose(out)!=0)ok=false;}else close(f);
  if(!ok){unlink(p.c_str());throw Error("Cannot write server key.");}
  return k;
 }
 struct stat st{};
 if(fd<0 || fstat(fd,&st)!=0||!S_ISREG(st.st_mode)||st.st_uid!=getuid()||(st.st_mode&0077)){
  if(fd>=0)close(fd);
  throw Error("Check ownership and permissions on server.pem. Only your account should have access.");
 }
 FILE *in=fdopen(fd,"r");
 if(!in){close(fd);throw Error("Cannot open server key.");}
 Key k(PEM_read_PrivateKey(in,nullptr,+[](char*,int,int,void*){return 0;},nullptr),EVP_PKEY_free);
 fclose(in);
 if(!k||EVP_PKEY_is_a(k.get(),"RSA")!=1||EVP_PKEY_get_bits(k.get())<2048||EVP_PKEY_get_bits(k.get())>8192)
  throw Error("The server key is damaged or unsupported.");
 return k;
}
string fingerprint(){
 auto key=readKey();
 int bits=EVP_PKEY_get_bits(key.get()),width=(bits+7)/8;
 std::vector<unsigned char> data(4+width*2);
 uint32_t length=htonl(bits);memcpy(data.data(),&length,4);
 int offset=4;
 for(const char* name:{OSSL_PKEY_PARAM_RSA_N,OSSL_PKEY_PARAM_RSA_E}){
  BIGNUM* v=nullptr;
  bool ok=EVP_PKEY_get_bn_param(key.get(),name,&v)==1 && BN_bn2binpad(v,data.data()+offset,width)==width;
  BN_free(v);
  if(!ok)throw Error("Cannot read server public key.");
  offset+=width;
 }
 char *hex=g_compute_checksum_for_data(G_CHECKSUM_SHA256,data.data(),data.size());
 string out=pretty(hex);g_free(hex);return out;
}
void addresses(){
 auto combo=GTK_COMBO_BOX_TEXT(network);
 gtk_combo_box_text_append(combo,"127.0.0.1","127.0.0.1   ·   This PC only");
 ifaddrs *all=nullptr;
 if(getifaddrs(&all)==0){
  for(auto i=all;i;i=i->ifa_next){
   if(!i->ifa_addr||i->ifa_addr->sa_family!=AF_INET||!(i->ifa_flags&IFF_UP)||(i->ifa_flags&IFF_LOOPBACK))continue;
   char buffer[INET_ADDRSTRLEN];
   auto ip=reinterpret_cast<sockaddr_in*>(i->ifa_addr);
   if(ip->sin_addr.s_addr==INADDR_ANY||!inet_ntop(AF_INET,&ip->sin_addr,buffer,sizeof buffer))continue;
   gtk_combo_box_text_append(combo,buffer,(string(buffer)+"   ·   "+i->ifa_name).c_str());
  }
  freeifaddrs(all);
 }
 gtk_combo_box_set_active(GTK_COMBO_BOX(network),0);
}
void showError(string msg){
 set(feedback,msg);visible(feedback,!msg.empty());
}
void report(const string &line){
 if(stopping)return;
 if(line.find("Listening for VNC connections")!=string::npos)set(status,"Listening on "+address);
 if(line.find("Address already in use")!=string::npos)details="Port already in use. Select a free port.";
 if(line.find("Accepted:")!=string::npos)set(status,"Connection request  ·  "+address);
 if(line.find("Server default pixel format")!=string::npos||line.find("Authenticated")!=string::npos)
  set(status,"Sharing desktop  ·  "+address);
 if(line.find("Closed:")!=string::npos||line.find("Closing ")!=string::npos)set(status,"Listening on "+address);
}
gboolean output(GIOChannel *c,GIOCondition cond,gpointer){
 while(true){
  gchar *line=nullptr;
  auto result=g_io_channel_read_line(c,&line,nullptr,nullptr,nullptr);
  if(result==G_IO_STATUS_NORMAL){report(line);g_free(line);continue;}
  if(result==G_IO_STATUS_AGAIN && !(cond&(G_IO_HUP|G_IO_ERR)))return G_SOURCE_CONTINUE;
  childOutput=0;return G_SOURCE_REMOVE;
 }
}
void reaped(GPid pid,gint,gpointer){
 g_spawn_close_pid(pid);helper=0;
 if(guard){g_source_remove(guard);guard=0;}
 if(childOutput){g_source_remove(childOutput);childOutput=0;}
 if(!stopping)showError(!details.empty()?details:wayland?
  "Sharing ended. Check the desktop portal, PipeWire, screen permissions and port.":
  "Sharing ended. Check the display, network address and port.");
 set(status,"Off  ·  This desktop is private");
 gtk_button_set_label(GTK_BUTTON(button),"Start sharing");
 gtk_style_context_remove_class(gtk_widget_get_style_context(button),"stop");style(button,"primary");
 enable(options,true);enable(button,true);stopping=false;
}
void stop(){
 if(!helper||stopping)return;
 stopping=true;enable(button,false);set(status,"Stopping…");
 kill(helper,SIGTERM);
 guard=g_timeout_add(1800,+[](gpointer)->gboolean{
  guard=0;if(helper&&stopping)kill(helper,SIGKILL);return G_SOURCE_REMOVE;
 },nullptr);
}
void run(W,gpointer){
 if(helper){stop();return;}
 showError("");details.clear();
 try{
  if(geteuid()==0)throw Error("Run Pine as a regular desktop user.");
  string name=value(account);
  if(name.empty()||name.size()>255||name.find_first_of("%*,:\r\n\t")!=string::npos)
   throw Error("Enter one exact account name. Lists and wildcards are disabled.");
  auto pw=getpwnam(name.c_str());
  if(!pw||!pw->pw_uid)throw Error("Kali must recognize this non-root account. Check the name with getent passwd.");
  string ip=gtk_combo_box_get_active_id(GTK_COMBO_BOX(network));
  auto number=to_string(gtk_spin_button_get_value_as_int(GTK_SPIN_BUTTON(port)));
  address=ip+":"+number;
  set(finger,fingerprint());
  std::vector<string> args{binaryDir()+(wayland?"/pine-wayland":"/pine-x11"),
   "-interface="+ip,"-rfbport="+number,"-SecurityTypes=RA2_256,RA2","-RequireUsername=1",
   "-PlainUsers="+name,"-PAMService=pine-vnc","-RSAKey="+path("server.pem"),
   "-NeverShared=1","-DisconnectClients=0","-IdleTimeout=900","-FrameRate=25",
   "-UseBlacklist=1","-BlacklistThreshold=5","-BlacklistTimeout=60","-Log=*:stderr:50"};
  if(!wayland)args.insert(args.end(),{"-QueryConnect=1","-QueryConnectTimeout=30",
      "-AcceptSetDesktopSize=0","-AcceptCutText=0","-SendCutText=0","-SendPrimary=0","-SetPrimary=0"});
  if(active(readonlySwitch))args.insert(args.end(),{"-AcceptKeyEvents=0","-AcceptPointerEvents=0"});
  std::vector<char*> av;for(auto &a:args)av.push_back(a.data());av.push_back(nullptr);
  GError *e=nullptr;int fd;auto parent=getpid();
  if(!g_spawn_async_with_pipes(nullptr,av.data(),nullptr,G_SPAWN_DO_NOT_REAP_CHILD,
   +[](gpointer p){if(prctl(PR_SET_PDEATHSIG,SIGKILL)<0||getppid()!=*static_cast<pid_t*>(p))_exit(1);},
   &parent,&helper,nullptr,nullptr,&fd,&e)){
    helper=0;string msg=e->message;g_error_free(e);throw Error(msg);
  }
  g_child_watch_add(helper,reaped,nullptr);
  auto ch=g_io_channel_unix_new(fd);
  g_io_channel_set_encoding(ch,nullptr,nullptr);g_io_channel_set_close_on_unref(ch,true);
  g_io_channel_set_flags(ch,GIOFlags(g_io_channel_get_flags(ch)|G_IO_FLAG_NONBLOCK),nullptr);
  childOutput=g_io_add_watch(ch,GIOCondition(G_IO_IN|G_IO_HUP|G_IO_ERR),output,nullptr);
  g_io_channel_unref(ch);
  enable(options,false);set(status,"Starting  ·  "+address);
  gtk_button_set_label(GTK_BUTTON(button),"Stop sharing");
  gtk_style_context_remove_class(gtk_widget_get_style_context(button),"primary");style(button,"stop");
 }catch(const std::exception& ex){showError(ex.what());}
}
}
int main(int argc,char **argv){
 if(argc==2&&string(argv[1])=="--version"){g_print("Pine VNC Server 1.0.0 - TigerVNC core 1.16.2\n");return 0;}
 start(argc,argv,"Pine VNC Server","pine-vnc-server");
 const char *session=getenv("XDG_SESSION_TYPE");
 wayland=session&&*session?string(session)=="wayland":getenv("WAYLAND_DISPLAY")!=nullptr;
 W outer=form("Server",wayland?"Share the current desktop   /   Wayland":"Share the current desktop   /   X11");
 gtk_container_add(GTK_CONTAINER(win),outer);W root=body(outer);
 status=label("Off  ·  This desktop is private","ok");add(root,status);
 options=col(12);add(root,options);
 auto line=row();add(options,line);
 network=gtk_combo_box_text_new();addresses();port=spin();
 field(line,"Listen on",network);field(line,"Port",port,false);
 account=entry("user@company.net");field(options,"Allowed account  ·  PAM",account,false);
 if(auto me=getpwuid(getuid()))put(account,me->pw_name);
 add(options,label("Use the exact domain or local login Kali recognizes. The viewer must send the same name.","hint",50));
 readonlySwitch=gtk_check_button_new_with_label("View only  ·  Block remote keyboard and mouse");add(options,readonlySwitch);
 add(root,label(wayland?"Starting allows this account to connect until you stop. Approve screen sharing in your desktop portal when prompted.":
   "Approve each connection on this desktop within 30 seconds. Closing this window stops sharing.","note",49));
 finger=label("Generated when sharing starts","finger");gtk_label_set_selectable(GTK_LABEL(finger),true);
 field(root,"Server fingerprint  ·  SHA-256",finger,false);
 feedback=label("","error",50);add(root,feedback);
 button=btn("Start sharing",G_CALLBACK(run),"primary");add(root,button);
 g_signal_connect(win,"destroy",G_CALLBACK(gtk_main_quit),nullptr);
 gtk_widget_show_all(win);visible(feedback,false);
 gtk_main();if(helper){kill(helper,SIGKILL);while(waitpid(helper,nullptr,0)<0&&errno==EINTR){}}
 return 0;
}
