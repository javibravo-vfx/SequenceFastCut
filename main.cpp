#include <QtWidgets>
#include <QMediaPlayer>
#include <QAudioOutput>
#include <QVideoSink>
#include <QVideoFrame>

struct Monitor:QWidget{
 QImage image;
 QString message="Drop a movie here";
 int rendered=0;
 Monitor(){setMinimumSize(160,90);setAttribute(Qt::WA_OpaquePaintEvent);}
 void clear(QString text){image={};message=text;rendered=0;update();}
 void paintEvent(QPaintEvent*) override{
  QPainter p(this);p.fillRect(rect(),QColor("#101011"));
  if(image.isNull()){
   p.setPen(QColor("#aaaaaf"));p.drawText(rect().adjusted(12,8,-12,-8),Qt::AlignCenter|Qt::TextWordWrap,message);return;
  }
  QRect target(QPoint(),image.size().scaled(size(),Qt::KeepAspectRatio));target.moveCenter(rect().center());
  p.setRenderHint(QPainter::SmoothPixmapTransform);p.drawImage(target,image);++rendered;
 }
};
#include <cmath>

QString seconds(int ms){return QString::number(ms/1000.,'f',3);}
QString clockText(int ms){return QTime(0,0).addMSecs(ms).toString("HH:mm:ss.zzz");}
QString clean(QString s){
 return s.trimmed().replace(QRegularExpression(R"rx([\\/:*?"<>|\x00-\x1f])rx"),"_").left(90);
}
struct Timeline:QSlider{
 QList<int> marks;
 double left=0,span=1,anchor=0,initial=1,origin=0;
 int mode=0,down=0;
 Timeline():QSlider(Qt::Horizontal){
  setFixedHeight(48);setFocusPolicy(Qt::NoFocus);setMouseTracking(true);
  setToolTip("Ctrl + drag to zoom • Middle drag to pan • Double-click to fit");
 }
 int extent()const{return qMax(1,width()-18);}
 double ratio(int x)const{return qBound(0.,(x-9.)/extent(),1.);}
 int at(int x)const{return qRound(left+span*ratio(x));}
 int px(double v)const{return 9+qRound((v-left)*extent()/span);}
 void moveTo(double pos){left=qBound(0.,pos,qMax(0.,maximum()-span));update();}
 void fit(){span=qMax(1,maximum());moveTo(0);}
 void follow(int t){if(!mode&&(t<left||t>left+span))moveTo(t-span*.35);}
 void zoom(double amount){
  span=qBound(qMin(250.,double(maximum())),amount,double(maximum()));
  moveTo(anchor-ratio(down)*span);
 }
 void paintEvent(QPaintEvent*)override{
  QPainter p(this);p.fillRect(rect(),QColor("#161618"));
  if(!maximum())return;
  p.setFont(QFont("Segoe UI",8));
  int step=1;
  for(int n:{1,2,5,10,20,50,100,200,500,1000,2000,5000,10000,15000,30000,60000,120000,300000,600000,1200000,3600000,7200000,14400000}){
   step=n;if(n*double(extent())/span>100)break;
  }
  for(int i=int(left/step)*step;i<=left+span;i+=step){
   int x=px(i);p.setPen(QColor("#99999e"));p.drawText(x+3,13,clockText(i).left(step>=1000?8:12));p.drawLine(x,11,x,21);
  }
  p.fillRect(9,25,extent(),4,QColor("#48484b"));
  if(marks.size()>1){
   int a=qBound(0,px(marks.first()),width()),b=qBound(0,px(marks.last()),width());
   p.fillRect(a,23,b-a,8,QColor("#24647b"));
  }
  for(int i=0;i<marks.size();i++){
   int x=px(marks[i]);if(x<0||x>width())continue;
   p.fillRect(x-1,19,2,16,QColor(i==0||i==marks.size()-1?"#ffbf54":"#55d9ff"));
  }
  int x=px(value());if(x>=0&&x<width())p.fillRect(x-1,1,2,36,Qt::white);
  p.fillRect(9,40,extent(),4,QColor("#39393c"));
  p.fillRect(9+int(left/maximum()*extent()),40,qMax(3,int(span/maximum()*extent())),4,QColor("#8a959d"));
 }
 void scrub(int x){setSliderPosition(at(x));}
 void mousePressEvent(QMouseEvent* e)override{
  if(!maximum())return;
  down=int(e->position().x());initial=span;origin=left;anchor=at(down);
  mode=e->modifiers().testFlag(Qt::ControlModifier)?2:e->button()==Qt::MiddleButton?3:e->position().y()>=38?4:1;
  if(mode==1){setSliderDown(true);scrub(down);}
  if(mode==4)moveTo(maximum()*ratio(down)-span/2);
 }
 void mouseMoveEvent(QMouseEvent* e)override{
  int x=int(e->position().x());
  if(mode==1)scrub(x);
  if(mode==2)zoom(initial*std::exp2((down-x)/85.));
  if(mode==3)moveTo(origin+(down-x)*span/extent());
  if(mode==4)moveTo(maximum()*ratio(x)-span/2);
 }
 void mouseReleaseEvent(QMouseEvent*)override{mode=0;setSliderDown(false);}
 void mouseDoubleClickEvent(QMouseEvent*)override{mode=0;setSliderDown(false);fit();}
 void wheelEvent(QWheelEvent* e)override{
  if(!maximum())return;
  down=int(e->position().x());anchor=at(down);zoom(span*std::exp2(-e->angleDelta().y()/240.));e->accept();
 }
};
static constexpr auto shotMime="application/x-sequencefastcut-shot";
struct ShotStrip:QListWidget{
 QPoint from;
 int pressedRow=-1;
 void mousePressEvent(QMouseEvent* event)override{
  from=event->position().toPoint();pressedRow=indexAt(event->position().toPoint()).row();
  QListWidget::mousePressEvent(event);
 }
 void mouseMoveEvent(QMouseEvent* e)override{
  if(pressedRow>=0&&(e->buttons()&Qt::LeftButton)){
   if((e->position().toPoint()-from).manhattanLength()>=QApplication::startDragDistance()){
    startDrag(Qt::CopyAction);pressedRow=-1;
   }
   return;
  }
  QListWidget::mouseMoveEvent(e);
 }
 void startDrag(Qt::DropActions)override{
  if(pressedRow<0||pressedRow>=count())return;
  auto drag=new QDrag(this);
  auto mime=new QMimeData;
  mime->setData(shotMime,QByteArray::number(pressedRow));drag->setMimeData(mime);
  drag->setPixmap(item(pressedRow)->icon().pixmap(120,72));
  drag->exec(Qt::CopyAction);drag->deleteLater();
 }
};
struct ReferenceList:QListWidget{
 std::function<void(int)> receive;
 bool accepts(QDropEvent* e){
  if(!e->mimeData()->hasFormat(shotMime)||!e->source()||!receive)return false;
  e->setDropAction(Qt::CopyAction);e->accept();return true;
 }
 void dragEnterEvent(QDragEnterEvent* e)override{if(accepts(e))setStyleSheet(styleSheet()+" QListWidget{border:1px solid #56cfff}");}
 void resetBorder(){setStyleSheet(styleSheet().section(" QListWidget{border:",0,0));}
 void dragMoveEvent(QDragMoveEvent* e)override{accepts(e);}
 void dragLeaveEvent(QDragLeaveEvent* e)override{resetBorder();e->accept();}
 void dropEvent(QDropEvent* e)override{
  resetBorder();if(accepts(e))receive(e->mimeData()->data(shotMime).toInt());
 }
};
struct Window:QWidget{
 QWidget controls,header,options;
 Monitor view;
 QVideoSink sink;
 QAudioOutput speaker;
 QPushButton loop{"Loop"};
 QTimer review;
 QList<QPair<int,int>> ranges;
 int currentRange=0;
 QWidget panel;
 ReferenceList refs;
 bool once=false;
 void cancelReview(){
  once=false;review.stop();ranges.clear();loop.setChecked(false);
 }
 void appendRef(QString name,int a,int b,QJsonArray marks){
  auto item=new QListWidgetItem(name+"\n"+clockText(a)+" – "+clockText(b),&refs);
  item->setData(Qt::UserRole,QJsonObject{{"name",name},{"in",a},{"out",b},{"cuts",marks}});
 }
 void addRef(){
  if(file.isEmpty())return;
  bool ok=false;
  auto name=QInputDialog::getText(this,"Add reference","Name",QLineEdit::Normal,QString("Sequence %1").arg(refs.count()+1),&ok);
  if(!ok||name.trimmed().isEmpty())return;
  QJsonArray marks;
  for(int c:cuts)if(c>start&&c<end)marks.append(c);
  appendRef(name.trimmed(),start,end,marks);
  status.setText("Added reference • Save list to keep your ranges");
 }
 void playRefs(bool all){
  if(refs.count()==0||file.isEmpty())return;
  reverse.stop();cancelReview();currentRange=0;
  for(int i=0;i<refs.count();i++){
   if(!all&&!refs.item(i)->isSelected())continue;
   auto r=refs.item(i)->data(Qt::UserRole).toJsonObject();
   ranges.append(qMakePair(r["in"].toInt(),r["out"].toInt()));
  }
  if(ranges.isEmpty()){status.setText("Select references first");return;}
  once=true;review.start();player.setPosition(ranges.first().first);player.play();
 }
 void listFile(bool saveList){
  if(file.isEmpty())return;
  auto path=saveList?QFileDialog::getSaveFileName(this,"Save references",QFileInfo(file).absolutePath()+"/References.json","References (*.json)"):
    QFileDialog::getOpenFileName(this,"Load references",QFileInfo(file).absolutePath(),"References (*.json)");
  if(path.isEmpty())return;
  if(saveList){
   QJsonArray entries;
   for(int i=0;i<refs.count();i++)entries.append(refs.item(i)->data(Qt::UserRole).toJsonObject());
   auto data=QJsonDocument(QJsonObject{{"movie",QFileInfo(file).fileName()},{"duration",duration},{"references",entries}}).toJson();
   QSaveFile dest(path);
   if(!dest.open(QIODevice::WriteOnly)||dest.write(data)!=data.size()||!dest.commit()){status.setText("Cannot save • "+dest.errorString());return;}
   status.setText("Saved • "+path);
  }else{
   QFile src(path);
   if(!src.open(QIODevice::ReadOnly)){status.setText(src.errorString());return;}
   auto obj=QJsonDocument::fromJson(src.readAll()).object();
   if(obj["movie"].toString()!=QFileInfo(file).fileName()||obj["duration"].toInt()!=duration||!obj["references"].isArray()){
    status.setText("Invalid list or different movie");return;
   }
   if(!discardRefs())return;
   cancelReview();refs.clear();
   for(auto val:obj["references"].toArray()){
    auto r=val.toObject();int a=r["in"].toInt(-1),b=r["out"].toInt(-1);
    if(a>=0&&a<b&&b<=duration)appendRef(r["name"].toString(),a,b,r["cuts"].toArray());
   }
   status.setText("Loaded • "+path);
  }
 }
 bool discardRefs(){
  return !refs.count()||QMessageBox::question(this,"References","Leave the current list? Unsaved changes will be lost.")==QMessageBox::Yes;
 }
 void closeEvent(QCloseEvent* event) override{
  if(!discardRefs()){event->ignore();return;}
  event->accept();
 }
 void setupRefs(){
  auto grid=new QGridLayout(&panel);grid->setContentsMargins(5,4,5,4);
  panel.setFixedWidth(264);
  grid->addWidget(new QLabel("REFERENCES"),0,0);
  auto add=[&](int row,int col,QString label,auto fn){
   auto p=new QPushButton(label);grid->addWidget(p,row,col);connect(p,&QPushButton::clicked,this,fn);
  };
  add(0,1,"+ In / Out",[this]{addRef();});
  refs.setDragDropMode(QAbstractItemView::DropOnly);refs.setAcceptDrops(true);refs.viewport()->setAcceptDrops(true);
  refs.receive=[this](int i){
   if(busy||i<0||i+1>=cuts.size())return;
   int a=cuts[i],b=cuts[i+1];
   QTimer::singleShot(0,this,[this,a,b,i]{
    bool ok=false;
    QString name=QInputDialog::getText(this,"Add shot to References","Shot name",QLineEdit::Normal,
     QString("Shot %1").arg(i+1,4,10,QChar('0')),&ok).trimmed();
    if(!ok||name.isEmpty())return;
    appendRef(name,a,b,QJsonArray{});
    refs.setCurrentRow(refs.count()-1,QItemSelectionModel::ClearAndSelect);
    refs.scrollToBottom();status.setText("Added shot • Save list to keep it");
   });
  };
  refs.setSelectionMode(QAbstractItemView::ExtendedSelection);
  refs.setStyleSheet("QListWidget::item{padding:7px;border-bottom:1px solid #272729}");
  grid->addWidget(&refs,1,0,1,2);
  grid->addWidget(new QLabel("Drop a shot here"),2,0);
  add(2,1,"Rename",[this]{
   auto item=refs.currentItem();if(!item)return;
   auto r=item->data(Qt::UserRole).toJsonObject();bool ok=false;
   auto name=QInputDialog::getText(this,"Rename reference","Name",QLineEdit::Normal,r["name"].toString(),&ok).trimmed();
   if(!ok||name.isEmpty())return;
   r["name"]=name;item->setData(Qt::UserRole,r);
   item->setText(name+"\n"+clockText(r["in"].toInt())+" – "+clockText(r["out"].toInt()));
  });
  add(3,0,"Play all",[this]{playRefs(true);});
  add(3,1,"Play selected",[this]{playRefs(false);});
  add(4,0,"Save list",[this]{listFile(true);});
  add(4,1,"Load list",[this]{listFile(false);});
  add(5,0,"Remove",[this]{cancelReview();qDeleteAll(refs.selectedItems());});
  add(5,1,"Full movie",[this]{if(file.isEmpty())return;cancelReview();player.pause();start=0;end=duration;cuts.clear();refresh(false);});
  connect(&refs,&QListWidget::itemDoubleClicked,this,[this](QListWidgetItem* item){
   auto r=item->data(Qt::UserRole).toJsonObject();
   start=r["in"].toInt();end=r["out"].toInt();seq.setText(r["name"].toString());cuts.clear();
   for(auto mark:r["cuts"].toArray())if(mark.toInt()>start&&mark.toInt()<end&&!cuts.contains(mark.toInt()))cuts<<mark.toInt();
   seek(start);refresh();
  });
  panel.hide();
 }
 void startReview(){
  once=false;
  ranges.clear();currentRange=0;
  if(!loop.isChecked()||busy||file.isEmpty()||cuts.size()<2)return;
  for(int i=0;i<shots.count();i++)if(shots.item(i)->isSelected()){
   if(!ranges.isEmpty()&&ranges.last().second==cuts[i])ranges.last().second=cuts[i+1];
   else ranges.append(qMakePair(cuts[i],cuts[i+1]));
  }
  if(ranges.isEmpty())ranges.append(qMakePair(start,end));
  player.setPosition(ranges.first().first);player.play();
 }
 void advanceReview(){
  if(ranges.isEmpty()||busy)return;
  bool eof=player.mediaStatus()==QMediaPlayer::EndOfMedia;
  if(!eof&&(!player.isPlaying()||player.position()<ranges[currentRange].second))return;
  if(once&&currentRange+1>=ranges.size()){player.pause();cancelReview();status.setText("End of references");return;}
  currentRange=(currentRange+1)%ranges.size();
  player.setPosition(ranges[currentRange].first);
  if(eof)player.play();
 }
 QMediaPlayer player;
 Timeline timeline;
 QLabel info,status,title;
 ShotStrip shots;
 QLineEdit film,seq;
 QComboBox codec,quality,sizeMode;
 QCheckBox audio{"Audio"},gpu{"NVENC"};
 QSpinBox sensitivity,handles;
 QProcess proc,thumb;
 QPushButton stop{"Stop"};
 QString file,folder,tmp,out;
 QStringList color;
 QList<int> cuts;
 int start=0,end=0,duration=0,index=0;
 double fps=24;
 bool busy=false,hdr=false;
 int generation=0;
 QString exe(QString name){return QCoreApplication::applicationDirPath()+"/media/"+name+".exe";}
 void lock(bool b){
  busy=b;header.setEnabled(!b); controls.setEnabled(!b);stop.setVisible(b);timeline.setEnabled(!b);shots.setEnabled(!b);
  panel.setEnabled(!b);if(b){reverse.stop();cancelReview();player.pause();++generation;thumb.kill();}
 }
 void finish(QString msg){
  if(file.isEmpty())view.clear(msg);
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
 void seek(int t){reverse.stop();cancelReview();timeline.follow(t);player.pause();timeline.setValue(t);player.setPosition(timeline.value());}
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
  thumb.start(exe("ffmpeg"),{"-v","error","-ss",seconds(cuts[row]),"-i",file,"-frames:v","1","-vf","scale=144:-2","-c:v","mjpeg","-f","image2pipe","-"});
 }
 void refresh(bool pics=true){
  cancelReview();
  cuts.removeIf([&](int n){return n<=start||n>=end;});
  cuts<<start<<end;std::sort(cuts.begin(),cuts.end());
  shots.setVisible(pics);timeline.marks=cuts;timeline.update();shots.clear();
  for(int i=1;i<cuts.size();++i){
   auto item=new QListWidgetItem(QString("#%1   %2 s").arg(i,4,10,QChar('0')).arg(seconds(cuts[i]-cuts[i-1])),&shots);
   item->setToolTip(clockText(cuts[i-1])+" - "+clockText(cuts[i]));
  }
  ++generation;thumb.kill();
  if(pics)preview(0,generation);
  status.setText(QString("IN  %1     OUT  %2      •      %3 shots      %4").arg(clockText(start),clockText(end)).arg(shots.count()).arg(hdr?"HDR • HEVC only":""));
 }
 void open(QString path){
  if(busy||path.isEmpty()||!discardRefs())return;refs.clear();
  lock(true);file.clear();shots.clear();player.setSource({});view.clear("Reading video…");status.setText("Reading video…");
  run("ffprobe",{"-v","error","-select_streams","v:0","-show_streams","-show_format","-of","json",path},[=](bool ok,QByteArray data,QString err){
   auto obj=QJsonDocument::fromJson(data).object();
   auto v=obj["streams"].toArray().at(0).toObject();
   duration=qRound(obj["format"].toObject()["duration"].toString().toDouble()*1000);
   if(!ok||v.isEmpty()||duration<=0){finish(err.isEmpty()?"Cannot read video or duration":err.left(300));return;}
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
   file=path;title.setText(QFileInfo(file).fileName());film.setText(QFileInfo(path).completeBaseName());seq.setText("secuencia");
   start=0;end=duration;cuts.clear();timeline.setRange(0,end);timeline.fit();timeline.setValue(0);
   view.clear("Opening video…");
   player.setSource(QUrl::fromLocalFile(file));player.play();
   QTimer::singleShot(10000,this,[this,path]{
    if(file==path&&view.image.isNull()&&view.message=="Opening video…")
     view.clear("No frame received. Check the video track or try another MKV.");
   });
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
  if(action==0&&t<duration){if(t>=end)end=duration;start=t;}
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
 ~Window() override{
  qApp->removeEventFilter(this);reverse.stop();review.stop();
  for(auto obj:findChildren<QObject*>())obj->disconnect(this);
  player.stop();player.setVideoSink(nullptr);player.setAudioOutput(nullptr);
  for(auto p:{&proc,&thumb})if(p->state()!=QProcess::NotRunning){p->kill();p->waitForFinished(2000);}
 }
 Window(){
  setWindowTitle("SequenceFastCut   /   0.4.2");resize(1180,740);setAcceptDrops(true);
  setStyleSheet(R"(
  QWidget{background:#1c1c1e;color:#eeeeef;font:9pt 'Segoe UI'}
  QPushButton,QLineEdit,QSpinBox,QComboBox{background:#242426;border:1px solid #38383b;padding:5px 8px;border-radius:2px;min-height:18px}
  QPushButton{border-color:transparent}
  QPushButton:hover,QPushButton:checked,QComboBox:hover{background:#343437;border-color:#49494b}
  QPushButton:pressed{background:#414144}
  QPushButton#primary{color:#65d7ff;border-color:#365666}
  QWidget:disabled{color:#818184}
  QListWidget{background:#121214;border:0;outline:0}
  QListWidget::item:selected{background:#243944;border:1px solid #49caff}
  QLabel{color:#bdbdc1}
  QSlider::groove:horizontal{background:#48484b;height:3px}
  QSlider::sub-page:horizontal{background:#4fcaff}
  QSlider::handle:horizontal{background:white;width:10px;margin:-4px 0;border-radius:5px}
  QScrollBar:horizontal{height:10px;background:#171719}
  QScrollBar::handle:horizontal{background:#555558;min-width:24px}
  )");
  auto dark=reinterpret_cast<long (__stdcall *)(void*,unsigned long,const void*,unsigned long)>(QLibrary::resolve("dwmapi","DwmSetWindowAttribute"));
  int yes=1;if(dark)dark(reinterpret_cast<void*>(winId()),20,&yes,sizeof(yes));
  auto root=new QVBoxLayout(this);root->setContentsMargins(6,3,6,4);root->setSpacing(4);
  auto top=new QGridLayout(&header);top->setContentsMargins(0,1,0,2);
  top->setColumnStretch(0,1);top->setColumnStretch(2,1);top->setColumnMinimumWidth(2,145);
  auto icon=[](QString name,QString glyph){
   auto p=new QPushButton(glyph);p->setFixedSize(36,32);p->setToolTip(name);p->setAccessibleName(name);
   p->setStyleSheet("font:14pt 'Segoe MDL2 Assets';padding:0px");return p;
  };
  auto browse=icon("Open video",QString(QChar(0xe8e5)));
  auto full=icon("Full screen • Esc to exit",QString(QChar(0xe740)));
  auto left=new QHBoxLayout;left->addWidget(browse);
  auto showRefs=new QPushButton("References");showRefs->setCheckable(true);left->addWidget(showRefs);left->addStretch();
  connect(showRefs,&QPushButton::toggled,&panel,&QWidget::setVisible);
  top->addLayout(left,0,0);top->addWidget(full,0,2,Qt::AlignRight);
  title.setTextFormat(Qt::PlainText);title.setAlignment(Qt::AlignCenter);title.setText("SequenceFastCut");
  title.setSizePolicy(QSizePolicy::Ignored,QSizePolicy::Preferred);title.setStyleSheet("color:white");
  top->setColumnStretch(1,5);top->addWidget(&title,0,1);root->addWidget(&header);
  connect(full,&QPushButton::clicked,this,[this]{isFullScreen()?showNormal():showFullScreen();});
  connect(new QShortcut(QKeySequence(Qt::Key_Escape),this),&QShortcut::activated,this,[this]{if(isFullScreen())showNormal();});
  player.setVideoSink(&sink);
  connect(&sink,&QVideoSink::videoFrameChanged,this,[this](const QVideoFrame &frame){
   if(!frame.isValid()||file.isEmpty())return;
   auto img=frame.toImage();
   if(img.isNull()){view.clear("Could not convert video frame");return;}
   view.image=img;view.update();
  });
  connect(&player,&QMediaPlayer::errorOccurred,this,[this](QMediaPlayer::Error,QString reason){
   if(file.isEmpty())return;
   view.clear("Playback error • "+reason);status.setText(reason.left(140));
  });
  connect(&player,&QMediaPlayer::mediaStatusChanged,this,[this](QMediaPlayer::MediaStatus st){
   if(st==QMediaPlayer::LoadedMedia&&!player.hasVideo()&&!file.isEmpty())view.clear("No playable video track found");
  });
  player.setAudioOutput(&speaker);
  auto middle=new QHBoxLayout;root->addLayout(middle,1);middle->addWidget(&view,1);setupRefs();middle->addWidget(&panel);root->addWidget(&timeline);
  auto rows=new QVBoxLayout(&controls);rows->setContentsMargins(0,0,0,0);
  auto bar=new QHBoxLayout;rows->addLayout(bar);
  auto button=[&](QString label,auto fn){
   auto p=new QPushButton(label);bar->addWidget(p);connect(p,&QPushButton::clicked,this,fn);return p;
  };
  connect(browse,&QPushButton::clicked,this,[this]{open(QFileDialog::getOpenFileName(this,"Open video",{},"Video (*.mkv *.mp4 *.mov *.m4v *.avi)"));});
  auto play=icon("Play / Pause",QString(QChar(0xe768)));bar->addWidget(play);
  connect(play,&QPushButton::clicked,this,[this]{toggle();});
  connect(&player,&QMediaPlayer::playbackStateChanged,this,[play](QMediaPlayer::PlaybackState state){play->setText(QString(QChar(state==QMediaPlayer::PlayingState?0xe769:0xe768)));});
  loop.setCheckable(true);loop.setToolTip("Loop selected shots in order • No selection = In to Out • R");
  loop.setStyleSheet("QPushButton:checked{background:#144960;color:#7fddff;border:1px solid #4fcaff}");
  bar->addWidget(&loop);
  connect(&loop,&QPushButton::toggled,this,[this](bool on){
   if(on&&file.isEmpty()){loop.setChecked(false);return;}
   if(on){reverse.stop();review.start();}else review.stop();
   startReview();
  });
  review.setTimerType(Qt::PreciseTimer);review.setInterval(10);
  connect(&review,&QTimer::timeout,this,[this]{advanceReview();});
  speed=new QComboBox;speed->addItems({"1×","0.5×","0.25×"});bar->addWidget(speed);
  connect(speed,&QComboBox::currentIndexChanged,this,[this](int i){player.setPlaybackRate(i==0?1.:i==1?.5:.25);});
  auto mute=button("Mute",[this]{speaker.setMuted(!speaker.isMuted());});mute->setCheckable(true);
  mute->setToolTip("Mute preview only");
  info.setText("00:00:00.000");bar->addWidget(&info);bar->addStretch();
  QStringList labels={"In [I]","Out [O]","+ Cut","Merge","Move cut"};
  for(int i=0;i<5;i++)button(labels[i],[=]{edit(i);});
  bar->addStretch();sensitivity.setRange(1,99);sensitivity.setValue(55);sensitivity.setPrefix("Sensitivity ");bar->addWidget(&sensitivity);
  button("Detect shots",[this]{detect();})->setObjectName("primary");
  auto settings=button("Options",[this]{options.setVisible(!options.isVisible());});
  settings->setCheckable(true);
  button("Export MP4",[this]{save();})->setObjectName("primary");
  bar=new QHBoxLayout(&options);bar->setContentsMargins(0,0,0,0);rows->addWidget(&options);options.hide();
  film.setPlaceholderText("Movie");seq.setPlaceholderText("Sequence");bar->addWidget(&film);bar->addWidget(&seq);
  codec.addItems({"H.264 • Compatible","HEVC • 10 bit"});quality.addItems({"Maximum","High","Compact"});quality.setCurrentIndex(1);
  handles.setPrefix("Handles ");gpu.setChecked(true);
  sizeMode.addItems({"Auto • up to UHD","1080p • Full + bars","1080p • Fit","UHD • Full + bars","UHD • Fit"});
  bar->addWidget(&sizeMode);bar->addWidget(&codec);bar->addWidget(&quality);bar->addWidget(&handles);bar->addWidget(&audio);bar->addWidget(&gpu);
  root->addWidget(&controls);
  shots.setSelectionMode(QAbstractItemView::ExtendedSelection);shots.setToolTip("Drag to References • Ctrl + click to pick shots • Shift for a range • R to loop");shots.setViewMode(QListView::IconMode);shots.setWrapping(false);shots.setMovement(QListView::Static);
  shots.setIconSize({144,82});shots.setGridSize({164,112});shots.setFixedHeight(136);
  root->addWidget(&shots);shots.hide();
  auto footer=new QHBoxLayout;root->addLayout(footer);footer->addWidget(&status,1);footer->addWidget(&stop);
  stop.hide();status.setMinimumWidth(0);status.setSizePolicy(QSizePolicy::Ignored,QSizePolicy::Preferred);status.setText("Drop an MKV, MP4 or MOV here");
  connect(&stop,&QPushButton::clicked,this,[this]{busy=false;proc.kill();proc.waitForFinished(1500);if(!tmp.isEmpty())QFile::remove(tmp);finish("Stopped");});
  view.setAcceptDrops(true);view.setFocusPolicy(Qt::ClickFocus);
  qApp->installEventFilter(this);
  connect(&reverse,&QTimer::timeout,this,[this]{
   int pos=qMax(0,base+int(elapsed.elapsed()*shuttle));
   timeline.setValue(pos);timeline.follow(pos);player.setPosition(pos);
   if(!pos)reverse.stop();
  });
  connect(&shots,&QListWidget::itemDoubleClicked,this,[this](QListWidgetItem* item){
   reverse.stop();cancelReview();
   shots.setCurrentItem(item,QItemSelectionModel::ClearAndSelect);
   loop.setChecked(true);view.setFocus();
  });
  connect(&shots,&QListWidget::itemSelectionChanged,this,[this]{if(loop.isChecked())startReview();});
  connect(&shots,&QListWidget::itemClicked,this,[this](QListWidgetItem* item){if(!loop.isChecked())seek(cuts[shots.row(item)]);});
  connect(&timeline,&QSlider::sliderMoved,this,[this](int v){seek(v);});
  connect(&player,&QMediaPlayer::positionChanged,this,[this](qint64 t){
   if(!timeline.isSliderDown()&&!reverse.isActive()){timeline.setValue(int(t));if(player.isPlaying())timeline.follow(int(t));}
   info.setText(clockText(int(t)));
  });
 }
 QComboBox *speed=nullptr;
 QTimer reverse;
 QElapsedTimer elapsed;
 int base=0,shuttle=0;
 void resetSpeed(){
  reverse.stop();shuttle=0;player.setPlaybackRate(1.);
  speed->setCurrentIndex(0);
 }
 void toggle(){
  if(reverse.isActive()||player.isPlaying()){reverse.stop();player.pause();shuttle=0;}
  else player.play();
 }
 void step(int dir){
  resetSpeed();
  auto frame=qRound64(timeline.value()*fps/1000.);
  seek(qRound((frame+dir)*1000./fps));
 }
 void jog(int dir){
  int rate=dir*shuttle>0?qMin(4,std::abs(shuttle)*2):1;
  resetSpeed();shuttle=dir*rate;
  if(dir<0){
   cancelReview();player.pause();base=timeline.value();elapsed.start();reverse.start(40);
  }else{
   player.setPlaybackRate(rate);player.play();
  }
 }
 bool eventFilter(QObject* obj,QEvent* event)override{
  auto w=qobject_cast<QWidget*>(obj);
  if(!w||w->window()!=this||busy)return false;
  auto type=event->type();
  if(type==QEvent::DragEnter||type==QEvent::DragMove||type==QEvent::Drop){
   auto d=static_cast<QDropEvent*>(event);
   if(!d->mimeData()->hasUrls())return false;
   auto path=d->mimeData()->urls().value(0).toLocalFile();
   if(path.isEmpty())return false;
   d->acceptProposedAction();
   if(type==QEvent::Drop)QTimer::singleShot(0,this,[this,path]{open(path);});
   return true;
  }
  if(type!=QEvent::KeyPress||file.isEmpty()||qobject_cast<QLineEdit*>(w)||qobject_cast<QAbstractSpinBox*>(w))return false;
  auto k=static_cast<QKeyEvent*>(event);
  if(k->modifiers()&(Qt::ControlModifier|Qt::AltModifier|Qt::MetaModifier))return false;
  switch(k->key()){
   case Qt::Key_I:edit(0);break;
   case Qt::Key_O:edit(1);break;
   case Qt::Key_Space:if(!k->isAutoRepeat())toggle();break;
   case Qt::Key_J:if(!k->isAutoRepeat())jog(-1);break;
   case Qt::Key_K:resetSpeed();player.pause();break;
   case Qt::Key_L:if(!k->isAutoRepeat())jog(1);break;
   case Qt::Key_R:if(!k->isAutoRepeat())loop.toggle();break;
   case Qt::Key_F:timeline.fit();break;
   case Qt::Key_Left:case Qt::Key_BracketLeft:case Qt::Key_Comma:step(-1);break;
   case Qt::Key_Right:case Qt::Key_BracketRight:case Qt::Key_Period:case Qt::Key_Semicolon:step(1);break;
   default:return false;
  }
  return true;
 }
};
int main(int argc,char** argv){
 qputenv("QT_MEDIA_BACKEND","ffmpeg");
 QApplication app(argc,argv);Window window;window.show();
 if(argc==3&&app.arguments().at(1)=="--smoke"){
  QTimer::singleShot(150,&window,[&]{
   QMimeData mime;mime.setUrls({QUrl::fromLocalFile(app.arguments().at(2))});
   auto pt=window.view.rect().center();
   QDragEnterEvent enter(pt,Qt::CopyAction,&mime,Qt::LeftButton,Qt::NoModifier);
   QApplication::sendEvent(&window.view,&enter);
   QDropEvent drop(pt,Qt::CopyAction,&mime,Qt::LeftButton,Qt::NoModifier);
   QApplication::sendEvent(&window.view,&drop);
   if(!drop.isAccepted())app.exit(3);
  });
  auto timer=new QTimer(&window);
  QObject::connect(timer,&QTimer::timeout,&window,[&]{
   if(window.view.rendered>=3&&window.player.position()>100&&!window.view.image.isNull()){
    auto grab=window.view.grab().toImage();
    int peak=0;
    for(int y=0;y<grab.height();y+=9)for(int x=0;x<grab.width();x+=9)peak=qMax(peak,qGray(grab.pixel(x,y)));
    if(peak>150){
     static bool thumbnails=false;
     if(!thumbnails){
      thumbnails=true;window.player.pause();window.cuts={1000,2000};window.refresh();
      return;
     }
     if(window.shots.count()!=3||window.shots.item(2)->icon().isNull())return;
     window.shots.selectAll();
     window.shots.itemDoubleClicked(window.shots.item(1));
     if(!window.loop.isChecked()||window.ranges.size()!=1||window.ranges.first()!=qMakePair(1000,2000)){app.exit(5);return;}
     window.timeline.down=window.timeline.width()/2;
     window.timeline.anchor=window.timeline.at(window.timeline.down);
     window.timeline.zoom(500);
     if(window.timeline.span!=500||std::abs(window.timeline.at(window.timeline.down)-window.timeline.anchor)>1){app.exit(6);return;}
     app.exit(0);
    }
   }
  });
  timer->start(120);
  QTimer::singleShot(16000,&window,[&]{
   QFile log(QCoreApplication::applicationDirPath()+"/smoke.log");
   if(log.open(QIODevice::WriteOnly))log.write((window.view.message+" "+window.status.text()+" "+window.player.errorString()+" frames "+QString::number(window.view.rendered)).toUtf8());
   app.exit(2);
  });
 }else if(argc>1)window.open(app.arguments().at(1));
 return app.exec();
}
