#include <QtWidgets>
#include <QMediaPlayer>
#include <QAudioOutput>
#include <QVideoWidget>
#include <cmath>

QString seconds(int ms){return QString::number(ms/1000.,'f',3);}
QString clockText(int ms){return QTime(0,0).addMSecs(ms).toString("HH:mm:ss.zzz");}
QString clean(QString s){
 return s.trimmed().replace(QRegularExpression(R"rx([\\/:*?"<>|\x00-\x1f])rx"),"_").left(90);
}
struct Timeline:QSlider{
 QList<int> marks;
 Timeline():QSlider(Qt::Horizontal){setMinimumHeight(28);}
 void paintEvent(QPaintEvent* e) override{
  QSlider::paintEvent(e);
  QPainter p(this);
  for(int i=0;i<marks.size();++i){
   int x=8+QStyle::sliderPositionFromValue(0,maximum(),marks[i],width()-16);
   p.setPen(QPen(i==0||i==marks.size()-1?QColor("#ffbf54"):QColor("#55d9ff"),2));
   p.drawLine(x,0,x,8);
  }
 }
 void mousePressEvent(QMouseEvent* e) override{
  setValue(QStyle::sliderValueFromPosition(0,maximum(),int(e->position().x())-8,width()-16));
  emit sliderMoved(value());
  QSlider::mousePressEvent(e);
 }
};
struct Window:QWidget{
 QVideoWidget view;
 QAudioOutput speaker;
 QMediaPlayer player;
 Timeline timeline;
 QLabel info,status;
 QListWidget shots;
 QLineEdit film,seq;
 QComboBox codec,quality,sizeMode;
 QCheckBox audio{"Audio"},gpu{"NVENC"};
 QSpinBox sensitivity,handles;
 QWidget controls;
 QProcess proc,thumb;
 QPushButton stop{"Stop"};
 QString file,folder,tmp,out;
 QStringList color;
 QList<int> cuts;
 int start=0,end=0,duration=0,index=0;
 double fps=24;
 bool busy=false,hdr=false;
 int generation=0;
 QString exe(QString name){return QCoreApplication::applicationDirPath()+"/"+name+".exe";}
 void lock(bool b){
  busy=b; controls.setEnabled(!b);stop.setEnabled(b);timeline.setEnabled(!b);shots.setEnabled(!b);
  if(b){player.pause();++generation;thumb.kill();}
 }
 void finish(QString msg){
  lock(false);status.setText(msg.left(160));
 }
 void run(QString program,QStringList args,std::function<void(bool,QByteArray,QString)> done){
  proc.disconnect(this);
  connect(&proc,&QProcess::finished,this,[this,done](int code,QProcess::ExitStatus state){
   if(busy)done(!code&&state==QProcess::NormalExit,proc.readAllStandardOutput(),QString::fromUtf8(proc.readAllStandardError()));
  });
  connect(&proc,&QProcess::errorOccurred,this,[this](QProcess::ProcessError e){
   if(e==QProcess::FailedToStart)finish(proc.errorString());
  });
  proc.start(exe(program),args);
 }
 void seek(int t){player.pause();timeline.setValue(t);player.setPosition(timeline.value());}
 void preview(int row,int id){
  if(id!=generation||row>=shots.count())return;
  if(thumb.state()!=QProcess::NotRunning){QTimer::singleShot(50,this,[=]{preview(row,id);});return;}
  thumb.disconnect(this);
  connect(&thumb,&QProcess::finished,this,[=]{
   QByteArray data=thumb.readAllStandardOutput();
   if(id!=generation)return;
   QPixmap pix;if(pix.loadFromData(data))shots.item(row)->setIcon(QIcon(pix));
   preview(row+1,id);
  });
  thumb.start(exe("ffmpeg"),{"-v","error","-ss",seconds((cuts[row]+cuts[row+1])/2),"-i",file,"-frames:v","1","-vf","scale=144:-2","-c:v","mjpeg","-f","image2pipe","-"});
 }
 void refresh(bool pics=true){
  cuts.removeIf([&](int n){return n<=start||n>=end;});
  cuts<<start<<end;std::sort(cuts.begin(),cuts.end());
  timeline.marks=cuts;timeline.update();shots.clear();
  for(int i=1;i<cuts.size();++i){
   auto item=new QListWidgetItem(QString("#%1   %2 s").arg(i,4,10,QChar('0')).arg(seconds(cuts[i]-cuts[i-1])),&shots);
   item->setToolTip(clockText(cuts[i-1])+" - "+clockText(cuts[i]));
  }
  ++generation;thumb.kill();
  if(pics)preview(0,generation);
  status.setText(QString("IN  %1     OUT  %2      •      %3 shots      %4").arg(clockText(start),clockText(end)).arg(shots.count()).arg(hdr?"HDR • HEVC only":""));
 }
 void open(QString path){
  if(busy||path.isEmpty())return;
  lock(true);file.clear();shots.clear();player.setSource({});status.setText("Reading video…");
  run("ffprobe",{"-v","error","-select_streams","v:0","-show_streams","-show_format","-of","json",path},[=](bool ok,QByteArray data,QString){
   auto obj=QJsonDocument::fromJson(data).object();
   auto v=obj["streams"].toArray().at(0).toObject();
   duration=qRound(obj["format"].toObject()["duration"].toString().toDouble()*1000);
   if(!ok||v.isEmpty()||duration<=0){finish("Cannot read video or duration");return;}
   auto rate=v["avg_frame_rate"].toString().split('/');
   fps=rate.value(0).toDouble()/rate.value(1).toDouble();
   if(!std::isfinite(fps)||fps<1||fps>500)fps=24;
   color.clear();
   for(QString k:QStringList{"color_range","color_space","color_transfer","color_primaries"}){
    auto val=v[k].toString();
    if(!val.isEmpty()&&val!="unknown"&&val!="reserved")
     color<<(k=="color_space"?"-colorspace":k=="color_transfer"?"-color_trc":"-"+k)<<val;
   }
   hdr=color.contains("smpte2084")||color.contains("arib-std-b67")||data.contains("DOVI configuration");
   codec.setCurrentIndex(hdr?1:0);
   file=path;film.setText(QFileInfo(path).completeBaseName());seq.setText("secuencia");
   start=0;end=duration;cuts.clear();timeline.setRange(0,end);timeline.setValue(0);
   player.setSource(QUrl::fromLocalFile(file));player.play();
   lock(false);refresh(false);
  });
 }
 void detect(){
  if(file.isEmpty())return;
  lock(true);status.setText("Detecting cuts…");
  QString filter="setpts=PTS-STARTPTS,scale=320:-2,select='gt(scene,"+QString::number((100-sensitivity.value())*.006)+")',metadata=mode=print:file=-";
  run("ffmpeg",{"-v","error","-ss",seconds(start),"-t",seconds(end-start),"-i",file,"-map","0:v:0","-vf",filter,"-an","-f","null","-"},[this](bool ok,QByteArray data,QString err){
   if(!ok){finish(err);return;}
   QString s=QString::fromUtf8(data);
   QRegularExpression re(R"(pts_time:\s*([0-9.eE+-]+))");
   auto it=re.globalMatch(s);cuts.clear();
   while(it.hasNext()){
    int t=start+qRound(it.next().captured(1).toDouble()*1000);
    if(t>start&&t<end&&!cuts.contains(t))cuts<<t;
   }
   lock(false);refresh();
  });
 }
 void encode(bool hw){
  if(index>=shots.count()){finish(QString("Done • %1 MP4 files in ").arg(index)+folder);return;}
  int pad=qRound(handles.value()*1000./fps);
  int a=qMax(0,cuts[index]-pad),b=qMin(duration,cuts[index+1]+pad);
  QString base=folder+"/"+clean(film.text())+"_"+clean(seq.text())+"_toma_"+QString::number(index+1).rightJustified(4,'0');
  out=base+".mp4";tmp=base+"."+QUuid::createUuid().toString(QUuid::Id128)+".mp4";
  if(QFile::exists(out)){finish("Already exists • "+out);return;}
  bool hevc=codec.currentIndex()==1;
  QString q=QString::number((hevc?17:15)+quality.currentIndex()*3);
  QStringList args={"-v","error","-n","-ss",seconds(a),"-i",file,"-t",seconds(b-a),"-map","0:v:0"};
  if(audio.isChecked())args<<"-map"<<"0:a:0?"<<"-c:a"<<"aac"<<"-ac"<<"2"<<"-b:a"<<"160k";
  QString filter="scale=w='min(3840,iw)':h='min(2160,ih)':force_original_aspect_ratio=decrease:force_divisible_by=2:flags=lanczos";
  int mode=sizeMode.currentIndex();
  if(mode){
   int w=mode<=2?1920:3840,h=mode<=2?1080:2160;
   filter=QString("scale=w='max(2,round(min(%1,%2*dar)/2)*2)':h='max(2,round(min(%2,%1/dar)/2)*2)':flags=lanczos,setsar=1").arg(w).arg(h);
   if(mode%2)filter+=QString(",pad=%1:%2:(ow-iw)/2:(oh-ih)/2:black").arg(w).arg(h);
  }
  args<<"-vf"<<filter
      <<"-pix_fmt"<<(hevc?(hw?"p010le":"yuv420p10le"):"yuv420p")<<"-c:v";
  if(hw)args<<(hevc?"hevc_nvenc":"h264_nvenc")<<"-preset"<<"p6"<<"-rc"<<"vbr"<<"-cq"<<q<<"-b:v"<<"0"<<"-spatial-aq"<<"1";
  else args<<(hevc?"libx265":"libx264")<<"-preset"<<"medium"<<"-crf"<<q;
  args<<"-tag:v"<<(hevc?"hvc1":"avc1")<<color<<"-movflags"<<"+faststart"<<tmp;
  status.setText(QString("Exporting %1 / %2 • %3").arg(index+1).arg(shots.count()).arg(hw?"NVENC":"CPU"));
  run("ffmpeg",args,[=](bool ok,QByteArray,QString err){
   if(!ok){QFile::remove(tmp);if(hw){gpu.setChecked(false);encode(false);}else finish(err.right(160));return;}
   if(!QFile::rename(tmp,out)){finish("Cannot rename "+tmp);return;}
   tmp.clear();++index;encode(gpu.isChecked());
  });
 }
 void save(){
  if(file.isEmpty()||clean(film.text()).isEmpty()||clean(seq.text()).isEmpty())return;
  if(hdr&&codec.currentIndex()==0){QMessageBox::warning(this,"HDR","Choose HEVC 10-bit to retain HDR. SDR conversion changes the image.");return;}
  if(hdr&&QMessageBox::question(this,"HDR","HDR playback requires compatible equipment. Dolby Vision, HDR10+ and mastering metadata may be lost. Continue?")!=QMessageBox::Yes)return;
  folder=QFileDialog::getExistingDirectory(this,"Export shots",QFileInfo(file).absolutePath());
  if(folder.isEmpty())return;
  lock(true);index=0;encode(gpu.isChecked());
 }
 void edit(int action){
  if(file.isEmpty())return;
  int t=timeline.value();
  if(action==0&&t<end)start=t;
  if(action==1&&t>start)end=t;
  if(action==2&&t>start&&t<end&&!cuts.contains(t))cuts<<t;
  if(action>=3){
   int i=shots.currentRow();
   if(i<=0){status.setText("Select shot 2 or later to edit its starting cut");return;}
   if(action==3)cuts.removeAt(i);
   else if(t>cuts[i-1]&&t<cuts[i+1])cuts[i]=t;
   else return;
  }
  refresh();
 }
 Window(){
  setWindowTitle("SequenceFastCut   /   0.1.1 beta");resize(1050,740);setAcceptDrops(true);
  setStyleSheet("QWidget{background:#161a20;color:#e0e6ee;font:10pt 'Segoe UI'} QPushButton,QLineEdit,QSpinBox,QComboBox{background:#29313b;border:1px solid #384351;padding:6px;border-radius:4px} QPushButton:hover{border-color:#52cef6} QPushButton#primary{background:#56d2f8;color:#102131;font-weight:bold} QListWidget{background:#101318;border:0} QListWidget::item:selected{background:#205674} QLabel{color:#82dfff}");
  auto root=new QVBoxLayout(this);
  player.setVideoOutput(&view);player.setAudioOutput(&speaker);
  root->addWidget(&view,1);root->addWidget(&timeline);
  auto rows=new QVBoxLayout(&controls);rows->setContentsMargins(0,0,0,0);
  auto bar=new QHBoxLayout;rows->addLayout(bar);
  auto button=[&](QString label,auto fn){
   auto p=new QPushButton(label);bar->addWidget(p);connect(p,&QPushButton::clicked,this,fn);return p;
  };
  button("Open…",[this]{open(QFileDialog::getOpenFileName(this,"Open video",{},"Video (*.mkv *.mp4 *.mov *.m4v *.avi)"));});
  button("Play / Pause",[this]{toggle();});bar->addWidget(&info);
  QStringList labels={"In [I]","Out [O]","+ Cut","Merge","Move cut"};
  for(int i=0;i<5;i++)button(labels[i],[=]{edit(i);});
  sensitivity.setRange(1,99);sensitivity.setValue(55);sensitivity.setPrefix("Sensitivity ");bar->addWidget(&sensitivity);
  button("Detect shots",[this]{detect();})->setObjectName("primary");
  bar=new QHBoxLayout;rows->addLayout(bar);
  film.setPlaceholderText("Movie");seq.setPlaceholderText("Sequence");bar->addWidget(&film);bar->addWidget(&seq);
  codec.addItems({"H.264 • Compatible","HEVC • 10 bit"});quality.addItems({"Maximum","High","Compact"});quality.setCurrentIndex(1);
  handles.setPrefix("Handles ");gpu.setChecked(true);
  sizeMode.addItems({"Auto • up to UHD","1080p • Full + bars","1080p • Fit","UHD • Full + bars","UHD • Fit"});
  bar->addWidget(&sizeMode);bar->addWidget(&codec);bar->addWidget(&quality);bar->addWidget(&handles);bar->addWidget(&audio);bar->addWidget(&gpu);
  button("Export MP4",[this]{save();})->setObjectName("primary");
  root->addWidget(&controls);
  shots.setViewMode(QListView::IconMode);shots.setWrapping(false);shots.setMovement(QListView::Static);
  shots.setIconSize({144,82});shots.setGridSize({164,112});shots.setFixedHeight(136);
  root->addWidget(&shots);
  auto footer=new QHBoxLayout;root->addLayout(footer);footer->addWidget(&status,1);footer->addWidget(&stop);
  stop.setEnabled(false);status.setText("Drop an MKV, MP4 or MOV here");
  connect(&stop,&QPushButton::clicked,this,[this]{busy=false;proc.kill();proc.waitForFinished(1500);if(!tmp.isEmpty())QFile::remove(tmp);finish("Stopped");});
  connect(&shots,&QListWidget::itemClicked,this,[this](QListWidgetItem* item){seek(cuts[shots.row(item)]);});
  connect(&timeline,&QSlider::sliderMoved,this,[this](int v){seek(v);});
  connect(&player,&QMediaPlayer::positionChanged,this,[this](qint64 t){
   if(!timeline.isSliderDown())timeline.setValue(int(t));
   info.setText(clockText(int(t)));
  });
 }
 void toggle(){if(player.isPlaying())player.pause();else player.play();}
 void keyPressEvent(QKeyEvent* e) override{
  if(busy)return;
  switch(e->key()){
   case Qt::Key_I:edit(0);break;
   case Qt::Key_O:edit(1);break;
   case Qt::Key_Space:toggle();break;
   case Qt::Key_Left:seek(timeline.value()-qRound(1000/fps));break;
   case Qt::Key_Right:seek(timeline.value()+qRound(1000/fps));break;
  }
 }
 void dragEnterEvent(QDragEnterEvent* e) override{if(!busy&&e->mimeData()->hasUrls())e->acceptProposedAction();}
 void dropEvent(QDropEvent* e) override{open(e->mimeData()->urls().value(0).toLocalFile());}
};
int main(int argc,char** argv){
 QApplication app(argc,argv);Window window;window.show();
 if(argc>1)window.open(app.arguments().at(1));
 return app.exec();
}
