using System;
using System.IO;
using System.Drawing;
using System.Drawing.Drawing2D;
using System.Globalization;
using System.Linq;
using System.Runtime.InteropServices;
using System.Threading.Tasks;
using System.Windows.Forms;
using System.Net;

sealed class Setup:Form {
 readonly Color night=Color.FromArgb(14,17,45), ice=Color.FromArgb(107,231,245),
  gold=Color.FromArgb(255,210,76), pink=Color.FromArgb(255,79,122), tile=Color.FromArgb(34,40,78);
 readonly TextBox path=new TextBox();
 readonly ComboBox display=new ComboBox(), preset=new ComboBox(), resolution=new ComboBox(), rate=new ComboBox();
 readonly ComboBox adapter=new ComboBox(), role=new ComboBox();
 readonly TextBox peer=new TextBox(), port=new TextBox();
 readonly Label pad=new Label(), status=new Label(), step=new Label();
 readonly Timer timer=new Timer();
 Button play,install,restore,bench,linkPlay;
 bool busy; float scale;
 [StructLayout(LayoutKind.Sequential)] struct State {
  public uint packet;public ushort buttons;public byte brake,gas;public short x,y,rx,ry;
 }
 [DllImport("xinput1_4.dll")]static extern int XInputGetState(int index,out State state);
 [DllImport("user32.dll")]static extern short GetAsyncKeyState(int key);
 int px(float n){return (int)Math.Round(n*scale);}
 Font Face(float n,bool bold){return new Font("Segoe UI",n*scale,bold?FontStyle.Bold:FontStyle.Regular,GraphicsUnit.Pixel);}
 T Place<T>(T c,int x,int y,int w,int h) where T:Control{
  c.Bounds=new Rectangle(px(x),px(y),px(w),px(h));Controls.Add(c);return c;
 }
 Label LabelAt(Label c,string text,int x,int y,int w,int h,Color ink,int size=15){
  c.UseMnemonic=false;c.Text=text;c.ForeColor=ink;c.Font=Face(size,true);c.TextAlign=ContentAlignment.MiddleLeft;c.AutoEllipsis=true;
  return Place(c,x,y,w,h);
 }
 Button ActionAt(string text,int x,int y,int w,Color color,Action action){
  Button b=new Button{Text=text,UseMnemonic=false,FlatStyle=FlatStyle.Flat,BackColor=color,ForeColor=color==tile?Color.White:night,Font=Face(15,true),Cursor=Cursors.Hand};
  b.FlatAppearance.BorderSize=0;b.Click+=(s,e)=>action();return Place(b,x,y,w,42);
 }
 void Choices(ComboBox c,string label,int x,int w,string[] options,int selected){
  LabelAt(new Label(),label,x,291,w,26,ice,14);
  c.DropDownStyle=ComboBoxStyle.DropDownList;c.Font=Face(16,true);c.FlatStyle=FlatStyle.Flat;
  c.BackColor=tile;c.ForeColor=Color.White;c.Items.AddRange(options);
  c.SelectedIndex=Math.Max(0,Math.Min(options.Length-1,selected));Place(c,x,321,w,36);
 }
 int Read(string key,int def){
  if(File.Exists(Kit.Ini))foreach(string line in File.ReadLines(Kit.Ini)){
   int n;if(line.StartsWith(key+"=")&&int.TryParse(line.Substring(key.Length+1).Split(' ')[0],out n))return n;
  }
  return def;
 }
 internal Setup(){
  using(Graphics g=CreateGraphics())scale=Math.Min(g.DpiX/96f,Math.Min(Screen.PrimaryScreen.WorkingArea.Height/820f,Screen.PrimaryScreen.WorkingArea.Width/860f));
  AutoScaleMode=AutoScaleMode.None;DoubleBuffered=true;StartPosition=FormStartPosition.CenterScreen;
  FormBorderStyle=FormBorderStyle.FixedSingle;MaximizeBox=false;BackColor=night;ForeColor=Color.White;
  Text="SDX  /  Portable setup";Font=Face(15,false);ClientSize=new Size(px(820),px(760));
  LabelAt(step,"01    YOUR GAME     /     SDX 1.003",34,143,750,28,gold);
  LabelAt(new Label(),"Choose the extracted folder containing Jennifer_VGA. Your original stays read-only.",34,174,760,26,Color.White,15);
  path.Font=Face(17,false);path.BackColor=tile;path.ForeColor=Color.White;path.BorderStyle=BorderStyle.FixedSingle;
  Place(path,34,214,508,32);
  ActionAt("Browse",556,206,106,tile,()=>{
   using(var d=new FolderBrowserDialog{Description="Choose or2g, disk0 or Jennifer",ShowNewFolderButton=false})
    if(d.ShowDialog()==DialogResult.OK)path.Text=d.SelectedPath;
  });
  ActionAt("Verify",674,206,112,ice,()=>{
   string input=path.Text;
   if(String.IsNullOrWhiteSpace(input)&&File.Exists(Kit.Installer))
    Work(()=>Kit.Doctor(),"Verified game files, settings and graphics driver.");
   else Work(()=>Kit.Verify(Kit.Find(input),null),"Original files verified.");
  });
  LabelAt(new Label(),"02    DISPLAY & GRAPHICS",34,260,750,26,gold);
  Choices(display,"DISPLAY",34,214,Screen.AllScreens.Select((s,i)=>(i+1)+"   /   "+s.Bounds.Width+" x "+s.Bounds.Height).ToArray(),Kit.Number(Kit.Monitor,0));
  Choices(preset,"PROFILE",263,206,new[]{"Arcade Original","Arcade Plus","Deluxe","Sunset Edition"},Read("coast",2));
  Choices(resolution,"INTERNAL SIZE",484,175,new[]{"1280 x 720","1600 x 900","1920 x 1080","2560 x 1440","3200 x 1800","3840 x 2160","2560 x 1080","3440 x 1440","3840 x 1600","3840 x 1080","5120 x 1440"},Read("resolution",2));
  Choices(rate,"REFRESH",674,112,new[]{"60 Hz","120 Hz"},Read("frame_rate",60)==120?1:0);
  LabelAt(new Label(),"03    LAN LINK     /     ADAPTER, PEER AND ROLE",34,368,760,24,gold,14);
  var adapters=Kit.Adapters();
  int adapterPick=0;string savedBind=Kit.LinkValue("bind","");
  for(int i=0;i<adapters.Length;i++)if(savedBind.Length>0&&adapters[i].EndsWith(savedBind))adapterPick=i;
  LabelAt(new Label(),"ADAPTER",34,392,360,22,ice,14);
  adapter.DropDownStyle=ComboBoxStyle.DropDownList;adapter.Font=Face(14,true);adapter.FlatStyle=FlatStyle.Flat;
  adapter.BackColor=tile;adapter.ForeColor=Color.White;adapter.Items.AddRange(adapters);adapter.DropDownWidth=px(520);
  adapter.SelectedIndex=Math.Max(0,Math.Min(adapters.Length-1,adapterPick));Place(adapter,34,414,360,32);
  LabelAt(new Label(),"ROLE",408,392,140,22,ice,14);
  role.DropDownStyle=ComboBoxStyle.DropDownList;role.Font=Face(14,true);role.FlatStyle=FlatStyle.Flat;
  role.BackColor=tile;role.ForeColor=Color.White;role.Items.AddRange(new[]{"Auto","Host / P1","Join / P2"});
  role.SelectedIndex=Kit.LinkValue("role","auto")=="host"?1:Kit.LinkValue("role","auto")=="join"?2:0;Place(role,408,414,140,32);
  LabelAt(new Label(),"PEER IP",562,392,140,22,ice,14);
  peer.Font=Face(16,true);peer.BackColor=tile;peer.ForeColor=Color.White;peer.BorderStyle=BorderStyle.FixedSingle;
  peer.Text=Kit.LinkValue("peer","192.168.0.2");Place(peer,562,414,140,32);
  LabelAt(new Label(),"PORT",716,392,70,22,ice,14);
  port.Font=Face(16,true);port.BackColor=tile;port.ForeColor=Color.White;port.BorderStyle=BorderStyle.FixedSingle;
  port.Text=Kit.LinkValue("port","27015");Place(port,716,414,70,32);
  LabelAt(new Label(),"04    INPUT CHECK     /     PRESS A BUTTON OR AN ARROW KEY",34,456,760,24,gold,14);
  LabelAt(pad,"",34,482,752,28,Color.White,15);
  LabelAt(status,"",34,514,752,52,ice,15);
  install=ActionAt("Build & install",34,575,184,gold,()=>Go(false));
  restore=ActionAt("Restore settings",229,575,166,tile,()=>Work(()=>Kit.Restore(),"Settings restored.",true));
  bench=ActionAt("Run benchmark",407,575,173,tile,()=>Go(true));
  play=ActionAt("Save & play",593,575,193,ice,()=>Go(false,true));
  LabelAt(new Label(),"Link Mode: Start.exe --link     /     Hold Shift to reopen setup",34,640,760,29,Color.FromArgb(220,236,245),14);
  linkPlay=ActionAt("Link Mode",593,680,193,gold,()=>GoLink());
  timer.Interval=90;timer.Tick+=(s,e)=>Input();timer.Start();
  FormClosing+=(s,e)=>{if(busy)e.Cancel=true;};
  FormClosed+=(s,e)=>timer.Dispose();
  Kit.Status=msg=>{if(IsHandleCreated&&!IsDisposed)BeginInvoke(new Action(()=>status.Text=msg));};
  UpdateButtons();
  status.Text=Kit.Issue().Length>0?Kit.Issue():Kit.Ready?"Ready. Run benchmark to test the selected settings during a short automatic drive.":
    "Setup downloads verified tools from MSYS2 (about 117 MB). Allow 3.2 GB free. The first local build takes several minutes.";
 }
 void UpdateButtons(){
  bool ok=Kit.Ready;
  play.Enabled=bench.Enabled=linkPlay.Enabled=ok;
  install.Text=ok||File.Exists(Kit.Installer)&&File.ReadAllText(Kit.Installer)==Kit.Version?"Rebuild":File.Exists(Kit.Ini)?"Upgrade":"Build & install";
  restore.Enabled=Directory.Exists(Kit.Backup);
  if(File.Exists(Path.Combine(Kit.Game,"Jennifer_VGA")))step.Text="01    LOCAL COPY     /     LEAVE BLANK TO REUSE";
 }
 void SaveLan(bool required){
  string pick=adapter.SelectedItem==null?"Any adapter   /   0.0.0.0":adapter.SelectedItem.ToString();
  int slash=pick.LastIndexOf("   /   ");
  string name=slash>0?pick.Substring(0,slash):"";
  string bind=slash>0?pick.Substring(slash+7):"";
  if(bind=="0.0.0.0"){name="";bind="";}
  int n;if(!int.TryParse(port.Text,out n)||n<1024||n>65535)n=27015;
  IPAddress ip;string peerIp=peer.Text.Trim();
  if(!IPAddress.TryParse(peerIp,out ip)||ip.AddressFamily!=System.Net.Sockets.AddressFamily.InterNetwork){
    if(required)throw new IOException("Enter the other cabinet IPv4 address.");
    peerIp=Kit.LinkValue("peer","192.168.0.2");
  }else peerIp=ip.ToString();
  string roleName=role.SelectedIndex==1?"host":role.SelectedIndex==2?"join":"auto";
  if(File.Exists(Kit.Ini))Kit.SaveLink(name,bind,peerIp,n,roleName);
 }
 void GoLink(){
  int s=display.SelectedIndex,p=preset.SelectedIndex,r=resolution.SelectedIndex,h=rate.SelectedIndex==1?120:60;
  bool changed=p!=Read("coast",2)||s!=Kit.Number(Kit.Monitor,0)||r!=Read("resolution",2)||h!=Read("frame_rate",60);
  if(File.Exists(Kit.Ini)&&p==Read("coast",2))p=-1;
  Work(()=>{if(changed)Kit.Apply(s,p,r,h);SaveLan(true);Start.Launch("--link");},"Ready to drive");
 }
 void Go(bool test,bool launch=false){
  int s=display.SelectedIndex,p=preset.SelectedIndex,r=resolution.SelectedIndex,h=rate.SelectedIndex==1?120:60;
  string input=path.Text;
  bool changed=p!=Read("coast",2)||s!=Kit.Number(Kit.Monitor,0)||r!=Read("resolution",2)||h!=Read("frame_rate",60);
  if(File.Exists(Kit.Ini)&&p==Read("coast",2))p=-1;
  if(test||launch){
    Work(()=>{if(changed)Kit.Apply(s,p,r,h);SaveLan(false);
       if(launch)Start.Launch();else Kit.Status(Start.Test());},
       launch?"Ready to drive":"");
  }else Work(()=>{Kit.Install(input,null,s,p,r,h);Kit.Graphics();if(File.Exists(Kit.Ini))SaveLan(false);},"Installation and graphics check complete. Choose Save & play or Run benchmark.");
 }
 async void Work(Action task,string done,bool reload=false){
  if(busy)return;busy=true;status.ForeColor=ice;status.Text="Working...";timer.Stop();
  foreach(Control c in Controls)if(!(c is Label))c.Enabled=false;
  try{
   await Task.Run(task);
   if(done.Length>0)status.Text=done;
   if(reload){
    display.SelectedIndex=Math.Max(0,Math.Min(display.Items.Count-1,Kit.Number(Kit.Monitor,0)));
    preset.SelectedIndex=Read("coast",2);resolution.SelectedIndex=Read("resolution",2);rate.SelectedIndex=Read("frame_rate",60)==120?1:0;
   }
  }catch(Exception e){status.ForeColor=pink;status.Text=e.Message;Kit.Report(e.ToString());}
  finally{
   foreach(Control c in Controls)c.Enabled=true;
   busy=false;UpdateButtons();timer.Start();
  }
 }
 void Input(){
  string t="";int n=0;
  if(ContainsFocus)for(int i=37;i<=40;i++)if(GetAsyncKeyState(i)<0)t+=((Keys)i).ToString()+"  ";
  for(int i=0;i<4;i++){
   State s;if(XInputGetState(i,out s)!=0)continue;
   if(n++<2){
    string button=(s.buttons&4096)!=0?"A":(s.buttons&8192)!=0?"B":(s.buttons&16384)!=0?"X":(s.buttons&32768)!=0?"Y":s.buttons==0?"—":s.buttons.ToString("X4");
    t+=String.Format("P{0}   Steer {1:+0;-0;0}%   LT {2}   RT {3}   {4}      ",i+1,s.x*100/32768,s.brake,s.gas,button);
   }
  }
  pad.Text=String.IsNullOrEmpty(t)?"Keyboard ready    /    No XInput pad detected":t;
 }
 protected override void OnPaint(PaintEventArgs e){
  base.OnPaint(e);Graphics g=e.Graphics;g.ScaleTransform(scale,scale);g.SmoothingMode=SmoothingMode.AntiAlias;
  using(var sky=new LinearGradientBrush(new Rectangle(0,0,820,130),Color.FromArgb(78,36,153),pink,90f))g.FillRectangle(sky,0,0,820,130);
  using(var sun=new SolidBrush(gold))for(int y=0;y<88;y++)if(y<52||y%8<5){
    float w=(float)Math.Sqrt(48*48-(y-48)*(y-48));g.FillRectangle(sun,648-w,y+9,w*2,1.3f);
  }
  using(var water=new SolidBrush(Color.FromArgb(20,152,191)))g.FillRectangle(water,0,97,820,36);
  using(var dark=new SolidBrush(night)){
   g.FillPolygon(dark,new[]{new Point(0,0),new Point(524,0),new Point(438,132),new Point(0,132)});
   foreach(int x in new[]{744,790}){
    g.FillPolygon(dark,new[]{new Point(x,38),new Point(x+4,38),new Point(x+27,129),new Point(x+15,129)});
    for(int i=0;i<9;i++){
     double a=i*.60-3.98;float dx=(float)Math.Cos(a)*54,dy=(float)Math.Sin(a)*31;
     using(GraphicsPath leaf=new GraphicsPath()){
       leaf.AddBezier(x,40,x+dx*.5f,22+dy,x+dx,35+dy,x+dx,47+dy);
       leaf.AddBezier(x+dx,47+dy,x+dx,35+dy,x+dx*.5f,38+dy,x,40);g.FillPath(dark,leaf);
     }
    }
   }
  }
  int j=0;foreach(Color c in new[]{pink,gold,Color.White})using(var stripe=new Pen(c,6))g.DrawLine(stripe,525+11*j,0,439+11*j++,132);
  using(var a=new SolidBrush(ice))using(var b=new SolidBrush(pink))using(var f=Face(14,true))using(var big=new Font("Segoe UI",39,FontStyle.Bold|FontStyle.Italic,GraphicsUnit.Pixel)){
    g.FillRectangle(a,0,130,820,3);g.DrawString("S D X     /     P O R T A B L E      +      "+Kit.Version,f,a,31,18);
    g.DrawString("OutRun 2 SP",big,b,31,47);g.DrawString("OutRun 2 SP",big,Brushes.White,29,44);
  }
 }
}
