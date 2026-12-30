#include <QtWidgets>
#include <memory>
#include <QMediaPlayer>
#include <QAudioOutput>
#include <QVideoSink>
#include <QVideoFrame>
#include "FrameReview.h"
enum class Glyph {Open, Pencil, Snapshot, Full, First, Previous, Reverse, Play, Next, Last, Pause, PrevShot, NextShot};
static QIcon viewerGlyph(Glyph glyph,bool active=false){
 QPixmap art(64,64);art.fill(Qt::transparent);
 QPainter p(&art);p.setRenderHint(QPainter::Antialiasing);p.scale(3.2,3.2);
 QColor ink(active?"#ffae49":"#dedede");
 p.setPen(QPen(ink,1.55,Qt::SolidLine,Qt::RoundCap,Qt::RoundJoin));
 if(glyph==Glyph::Open){
  p.drawPolyline(QPolygonF() << QPointF(2,13) << QPointF(2,4) << QPointF(8,4) << QPointF(10,6) << QPointF(17,6) << QPointF(17,9));
  p.drawPolygon(QPolygonF() << QPointF(2,16) << QPointF(4,9) << QPointF(19,9) << QPointF(17,16));
 }else if(glyph==Glyph::Pencil){
  p.drawPolygon(QPolygonF() << QPointF(3,17) << QPointF(4,12) << QPointF(14,2) << QPointF(18,6) << QPointF(8,16));
  p.drawLine(12,4,16,8);p.drawLine(4,12,8,16);
 }else if(glyph==Glyph::Snapshot){
  p.drawPolygon(QPolygonF() << QPointF(2,6) << QPointF(6,6) << QPointF(8,3) << QPointF(12,3) << QPointF(14,6) << QPointF(18,6) << QPointF(18,16) << QPointF(2,16));
  p.drawEllipse(QPointF(10,10.8),3.1,3.1);
 }else if(glyph==Glyph::Full){
  for(int i=0;i<4;++i){
   p.drawPolyline(QPolygonF() << QPointF(3,8) << QPointF(3,3) << QPointF(8,3));
   p.translate(20,0);p.rotate(90);
  }
 }else{
  if(glyph==Glyph::PrevShot||glyph==Glyph::First||glyph==Glyph::Previous||glyph==Glyph::Reverse){p.translate(20,0);p.scale(-1,1);}
  p.setPen(Qt::NoPen);p.setBrush(ink);
  if(glyph==Glyph::PrevShot||glyph==Glyph::NextShot){
   for(int x:{2,10})p.drawPolygon(QPolygonF()<<QPointF(x,4)<<QPointF(x+8,10)<<QPointF(x,16));
  }else if(glyph==Glyph::Pause){p.drawRect(5,4,3,12);p.drawRect(12,4,3,12);}
  else{
   bool last=glyph==Glyph::First||glyph==Glyph::Last,step=glyph==Glyph::Previous||glyph==Glyph::Next;
   if(last)p.drawRect(15,4,2,12);
   if(step)p.drawRect(3,4,2,12);
   qreal x=last?3:step?7:5;
   p.drawPolygon(QPolygonF() << QPointF(x,3.8) << QPointF(x+10.5,10) << QPointF(x,16.2));
  }
 }
 p.end();return QIcon(art);
}
static QPushButton *viewerButton(QString label,Glyph glyph){
 auto p=new QPushButton;p->setProperty("compact",true);
 p->setFixedSize(34,26);p->setToolTip(label);p->setAccessibleName(label);
 p->setIconSize({18,18});p->setIcon(viewerGlyph(glyph));return p;
}
struct Monitor:QWidget{
 QImage image,preview;
 QString reviewRoot,formatLabel;
 QJsonObject notes;
 QString frameKey;
 bool visibleMarks=true;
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
  p.setRenderHint(QPainter::SmoothPixmapTransform);p.drawImage(target,visibleMarks&&!preview.isNull()?preview:image);++rendered;
  if(visibleMarks&&notes.contains(frameKey))ReviewCanvas::paintMarks(p,target,notes.value(frameKey).toArray());
  if(!formatLabel.isEmpty()){
   p.setFont(QFont("Consolas",9));
   QRect badge(0,0,p.fontMetrics().horizontalAdvance(formatLabel)+14,21);
   badge.moveBottomLeft(QPoint(target.left()+6,target.bottom()-6));
   p.fillRect(badge,QColor(12,14,17,178));p.setPen(QColor("#c8cdd2"));
   p.drawText(badge,Qt::AlignCenter,formatLabel);
  }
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
 int mode=0,down=0; int dragX=0;
 Timeline():QSlider(Qt::Horizontal){
  setFixedHeight(48);setFocusPolicy(Qt::NoFocus);setMouseTracking(true);
  setToolTip("Ctrl + drag a range to zoom • Middle drag to pan • Double-click to fit");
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
  QPainter p(this);p.fillRect(rect(),QColor("#212121"));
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
   p.fillRect(a,25,b-a,4,QColor("#58735e"));
  }
  for(int i=0;i<marks.size();i++){
   int x=px(marks[i]);if(x<0||x>width())continue;
   p.fillRect(x-1,19,2,16,QColor(i==0||i==marks.size()-1?"#f14e48":"#aaaeb0"));
  }
  int x=px(value());if(x>=0&&x<width()){
   p.fillRect(x,15,1,22,QColor("#ffab42"));
   p.setPen(Qt::NoPen);p.setBrush(QColor("#ffab42"));
   p.drawPolygon(QPolygon() << QPoint(x-6,15) << QPoint(x+6,15) << QPoint(x,22));
  }
  p.fillRect(9,40,extent(),4,QColor("#39393c"));
  p.fillRect(9+int(left/maximum()*extent()),40,qMax(3,int(span/maximum()*extent())),4,QColor("#8a959d"));
  if(mode==2){
   int x=qMin(down,dragX),w=std::abs(dragX-down);
   p.fillRect(x,0,w,37,QColor(70,200,252,45));p.setPen(QPen(QColor("#69dfff"),2));
   p.drawLine(x,26,x+w,26);p.drawLine(x,2,x,36);p.drawLine(x+w,2,x+w,36);
  }
 }
 void scrub(int x){setSliderPosition(at(x));}
 void mousePressEvent(QMouseEvent* e)override{
  if(!maximum())return;
  down=int(e->position().x());initial=span;origin=left;anchor=at(down);dragX=down;
  mode=e->modifiers().testFlag(Qt::ControlModifier)?2:e->button()==Qt::MiddleButton?3:e->position().y()>=38?4:1;
  if(mode==1){setSliderDown(true);scrub(down);}
  if(mode==4)moveTo(maximum()*ratio(down)-span/2);
 }
 void mouseMoveEvent(QMouseEvent* e)override{
  int x=int(e->position().x());
  if(mode==1)scrub(x);
  if(mode==2){dragX=qBound(9,x,width()-9);update();}
  if(mode==3)moveTo(origin+(down-x)*span/extent());
  if(mode==4)moveTo(maximum()*ratio(x)-span/2);
 }
 void mouseReleaseEvent(QMouseEvent* e)override{
  if(mode==2){
   int a=at(down),b=at(int(e->position().x()));
   if(std::abs(a-b)>0){span=std::abs(a-b);moveTo(qMin(a,b));}
  }
  mode=0;setSliderDown(false);update();
 }
 void mouseDoubleClickEvent(QMouseEvent*)override{mode=0;setSliderDown(false);fit();}
 void wheelEvent(QWheelEvent* e)override{
  if(!maximum())return;
  down=int(e->position().x());anchor=at(down);zoom(span*std::exp2(-e->angleDelta().y()/240.));e->accept();
 }
};
static constexpr auto shotMime="application/x-sequencefastcut-shot";
// Keep the image area and the two caption columns stable across aspect ratios.
struct ShotDelegate final:QStyledItemDelegate{
 using QStyledItemDelegate::QStyledItemDelegate;
 QSize sizeHint(const QStyleOptionViewItem&,const QModelIndex&)const override{return {164,112};}
 void paint(QPainter* p,const QStyleOptionViewItem& o,const QModelIndex& index)const override{
  p->save();
  const bool sel=o.state.testFlag(QStyle::State_Selected);
  const bool hover=o.state.testFlag(QStyle::State_MouseOver);
  const QRect card=o.rect.adjusted(4,3,-4,-3);
  QRect cap=card;cap.setTop(card.bottom()-23);
  QRect image=card;image.setBottom(cap.top()-1);
  p->fillRect(image,QColor("#131313"));
  qvariant_cast<QIcon>(index.data(Qt::DecorationRole)).paint(p,image,Qt::AlignCenter);
  p->fillRect(cap,QColor(sel?"#493723":hover?"#414141":"#303030"));
  p->setPen(QColor(sel?"#f4a849":hover?"#777777":"#191919"));
  p->drawRect(card.adjusted(0,0,-1,-1));
  auto font=o.font;font.setPixelSize(12);font.setWeight(QFont::DemiBold);p->setFont(font);
  p->setPen(QColor(sel?"#ffbb62":"#e0e0e0"));
  cap.adjust(8,0,-8,0);
  p->drawText(cap,Qt::AlignLeft|Qt::AlignVCenter,QString("%1").arg(index.row()+1,4,10,QChar('0')));
  font.setFamily("Consolas");font.setWeight(QFont::Normal);p->setFont(font);
  p->setPen(QColor(sel?"#ffe1b7":"#bac0c6"));
  p->drawText(cap,Qt::AlignRight|Qt::AlignVCenter,index.data(Qt::UserRole+1).toString());
  p->restore();
 }
};

static QIcon stripIcon(bool grid){
 QIcon icon;
 for(bool on:{false,true}){
  QPixmap pm(72,72);pm.fill(Qt::transparent);
  QPainter p(&pm);p.scale(4.,4.);p.setRenderHint(QPainter::Antialiasing);
  QColor ink(on?"#ffb553":"#dedede");
  if(grid){
   p.setPen(Qt::NoPen);p.setBrush(ink);
   for(int x:{2,10})for(int y:{2,10})p.drawRoundedRect(QRectF(x,y,6,6),.8,.8);
  }else{
   p.setPen(QPen(ink,1.45,Qt::SolidLine,Qt::RoundCap,Qt::RoundJoin));
   p.drawPolygon(QPolygonF{{4,2},{14,2},{14,16},{9,12.5},{4,16}});
   p.drawLine(QPointF(7,6),QPointF(11,6));p.drawLine(QPointF(7,9),QPointF(10,9));
  }
  p.end();icon.addPixmap(pm,QIcon::Normal,on?QIcon::On:QIcon::Off);
 }
 return icon;
}
struct ShotStrip:QListWidget{
 QPoint from;
 int pressedRow=-1;
 void mousePressEvent(QMouseEvent* event)override{
  if(event->button()==Qt::RightButton){
   auto item=itemAt(event->position().toPoint());
   if(item&&!item->isSelected())setCurrentItem(item,QItemSelectionModel::ClearAndSelect);
   pressedRow=-1;event->accept();return;
  }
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
 QWidget controls,header,transport;
 int sourceW=0,sourceH=0;
 double sar=1;
 QDialog *settingsDialog=nullptr;
 QLabel *outputLabel=nullptr,*presetHint=nullptr,*sample=nullptr,*summary=nullptr;
 QSpinBox border;
 QPushButton *scan=nullptr;
 QProgressBar progress;
 QLabel percent;
 QByteArray progressBuffer;
 qint64 totalMs=0,doneMs=0;
 bool exporting=false,joining=false;
 static QString dimensions(QSize s){return QString("%1 × %2").arg(s.width()).arg(s.height());}
 static int even(double n){return qMax(2,2*qRound(n/2.));}
 struct LayoutSpec{
  QRect crop;
  QSize content,canvas;
  QString filter;
 };
 LayoutSpec layoutForExport()const{
  int w=qMax(2,sourceW),h=qMax(2,sourceH);
  int mode=sizeMode.currentIndex();
  bool uhd=mode>=5;
  int W=uhd?3840:1920,H=uhd?2160:1080;
  int format=mode?1+(mode-1)%4:0;
  int trim=format>=3?qMin(border.value(),(h-2)/2):0;
  QRect crop(0,trim,w,h-2*trim);
  double dar=w*sar/crop.height();
  QSize canvas,content;
  if(!format){
   double scale=qMin(1.,qMin(3840./(w*sar),2160./h));
   canvas=content=QSize(even(w*sar*scale),even(h*scale));
  }else if(format==4){
   double portrait=double(H)/W;
   if(dar>portrait){
    int cw=qMin(w,even(crop.height()*portrait/sar));
    crop.setX((w-cw)/2);crop.setWidth(cw);
   }else{
    int ch=qMin(crop.height(),even(w*sar/portrait));
    crop=QRect(0,(h-ch)/2,w,ch);
   }
   canvas=content=QSize(H,W);
  }else{
   content=QSize(even(qMin(double(W),H*dar)),even(qMin(double(H),W/dar)));
   canvas=format==1?QSize(W,H):content;
  }
  QString filter;
  if(crop!=QRect(0,0,w,h))filter=QString("crop=w=%1:h=%2:x=%3:y=%4:exact=1,").arg(crop.width()).arg(crop.height()).arg(crop.x()).arg(crop.y());
  filter+=QString("scale=%1:%2:flags=lanczos,setsar=1").arg(content.width()).arg(content.height());
  if(canvas!=content)filter+=QString(",pad=%1:%2:(ow-iw)/2:(oh-ih)/2:black").arg(canvas.width()).arg(canvas.height());
  return {crop,content,canvas,filter};
 }
 static int detectBars(const QImage &frame){
  if(frame.isNull()||frame.height()<32)return 0;
  auto dark=[&](int y){
   int lit=0,count=0;
   for(int x=frame.width()/20;x<frame.width()*19/20;x+=qMax(1,frame.width()/160)){
    ++count;if(qGray(frame.pixel(x,y))>26)++lit;
   }
   return lit*100<=count;
  };
  int a=0,b=0,limit=frame.height()/3;
  while(a<limit&&dark(a))++a;
  while(b<limit&&dark(frame.height()-1-b))++b;
  if(a>=limit||b>=limit||qMin(a,b)<3||std::abs(a-b)>qMax(4,frame.height()/100))return 0;
  return qMin(a,b);
 }
 void scanBars(){
  if(view.image.isNull())return;
  border.setValue(qRound(detectBars(view.image)*double(sourceH)/view.image.height()));
  updateOptions();
 }
 void updateOptions(){
  if(!outputLabel)return;
  auto spec=layoutForExport();
  int mode=sizeMode.currentIndex(),fmt=mode?1+(mode-1)%4:0;
  border.setEnabled(fmt>=3);scan->setEnabled(fmt>=3&&!view.image.isNull());
  QStringList tips={"Source aspect • up to UHD, no upscale","Full 16:9 canvas • adds bars if needed","Fit to canvas • keeps the full picture","Wide • trim top and bottom, preserve movie aspect","Vertical 9:16 • center crop, no stretching"};
  presetHint->setText(tips.at(fmt));
  QString result=sourceW?dimensions(spec.canvas):"Open a movie";
  outputLabel->setText(result);
  summary->setText(sourceW?result+"   ·   "+(codec.currentIndex()?"HEVC 10-bit":"H.264"):"");
  QPixmap pix(244,148);pix.fill(QColor("#101012"));QPainter p(&pix);
  if(!view.image.isNull()&&sourceW&&sourceH){
   auto scaled=spec.canvas.scaled(232,136,Qt::KeepAspectRatio);
   QRectF area{QPointF(),QSizeF(scaled)};area.moveCenter(QPointF(122,74));
   p.fillRect(area,Qt::black);
   QRectF picture(0,0,area.width()*spec.content.width()/spec.canvas.width(),area.height()*spec.content.height()/spec.canvas.height());
   picture.moveCenter(area.center());
   QRectF src(spec.crop);
   double sx=double(view.image.width())/sourceW,sy=double(view.image.height())/sourceH;
   p.setRenderHint(QPainter::SmoothPixmapTransform);
   p.drawImage(picture,view.image,QRectF(src.x()*sx,src.y()*sy,src.width()*sx,src.height()*sy));
   p.setPen(QColor("#585d62"));p.drawRect(area);
  }
  p.end();sample->setPixmap(pix);
 }
 QString iniPath()const{
  auto dir=QStandardPaths::writableLocation(QStandardPaths::AppLocalDataLocation);
  QDir().mkpath(dir);return dir+"/preferences.ini";
 }
 QString directory(QString key)const{
  auto fallback=file.isEmpty()?QStandardPaths::writableLocation(QStandardPaths::MoviesLocation):QFileInfo(file).absolutePath();
  return QSettings(iniPath(),QSettings::IniFormat).value("paths/"+key,fallback).toString();
 }
 void remember(QString key,QString dir){
  if(!dir.isEmpty())QSettings(iniPath(),QSettings::IniFormat).setValue("paths/"+key,dir);
 }
 void beginProgress(){
  totalMs=doneMs=0;joining=false;exporting=true;
  int pad=staging?0:qRound(handles.value()*1000./fps);
  for(auto r:jobs)totalMs+=qMin(duration,r.second+pad)-qMax(0,r.first-pad);
  progress.setValue(0);percent.setText("0%");progress.show();percent.show();
 }
 void report(qint64 ms){
  if(!exporting||totalMs<=0)return;
  double ratio=joining?.95+.05*ms/totalMs:(staging?.95:1.)*(doneMs+ms)/totalMs;
  int n=qBound(0,int(100*ratio),99);
  if(n>=progress.value()){progress.setValue(n);percent.setText(QString::number(n)+"%");}
 }

 void buildOptions(){
  settingsDialog=new QDialog(this,Qt::Dialog|Qt::WindowCloseButtonHint);
  settingsDialog->setWindowTitle("Export settings");
  settingsDialog->setMinimumWidth(670);
  auto layout=new QVBoxLayout(settingsDialog);
  layout->setContentsMargins(20,16,20,16);layout->setSpacing(12);
  auto heading=[&](QString text){
   auto label=new QLabel(text);label->setStyleSheet("color:#72d6f8;font:600 9pt 'Segoe UI';padding-top:2px");
   layout->addWidget(label);
  };
  auto line=[&]{
   auto rule=new QFrame;rule->setFixedHeight(1);rule->setStyleSheet("background:#38383d");layout->addWidget(rule);
  };
  heading("PICTURE");
  auto first=new QHBoxLayout;first->setSpacing(20);layout->addLayout(first);
  auto format=new QVBoxLayout;format->setSpacing(7);first->addLayout(format,1);
  sizeMode.addItems({"Auto   /   Original up to UHD",
    "1080p   /   Full frame   16:9","1080p   /   Fit original","1080p   /   Wide","1080p   /   Vertical   9:16",
    "UHD   /   Full frame   16:9","UHD   /   Fit original","UHD   /   Wide","UHD   /   Vertical   9:16"});
  sizeMode.setMaxVisibleItems(10);
  format->addWidget(&sizeMode);
  presetHint=new QLabel;format->addWidget(presetHint);
  auto cropRow=new QHBoxLayout;format->addLayout(cropRow);
  cropRow->addWidget(new QLabel("Top / bottom"));border.setSuffix(" px");border.setMinimumWidth(98);
  border.setToolTip("Pixels removed from each edge of the source frame");
  cropRow->addWidget(&border);scan=new QPushButton("Detect bars");scan->setAutoDefault(false);
  scan->setToolTip("Sample the paused frame. Use a bright shot and check the preview.");
  cropRow->addWidget(scan);format->addStretch();
  auto right=new QVBoxLayout;first->addLayout(right);
  sample=new QLabel;sample->setFixedSize(244,148);right->addWidget(sample);
  outputLabel=new QLabel;outputLabel->setAlignment(Qt::AlignCenter);
  outputLabel->setStyleSheet("color:white;font:600 11pt 'Segoe UI'");right->addWidget(outputLabel);
  line();heading("ENCODING");
  auto grid=new QGridLayout;grid->setHorizontalSpacing(12);grid->setVerticalSpacing(5);layout->addLayout(grid);
  codec.addItems({"H.264   /   Compatible","HEVC   /   10-bit"});quality.addItems({"Maximum","High","Compact"});quality.setCurrentIndex(1);
  handles.setRange(0,999);handles.setSuffix(" frames");handles.setToolTip("Separate files only");
  gpu.setText("NVIDIA NVENC");gpu.setChecked(true);audio.setText("Include audio");
  auto field=[&](int column,QString label,QWidget* control){
   grid->addWidget(new QLabel(label),0,column);grid->addWidget(control,1,column);
  };
  field(0,"Video codec",&codec);field(1,"Quality",&quality);field(2,"Handles per side",&handles);
  grid->addWidget(&gpu,2,0);grid->addWidget(&audio,2,1);grid->addWidget(new QLabel("Separate files only"),2,2);
  line();heading("FILE NAMING");
  auto names=new QGridLayout;layout->addLayout(names);
  film.setPlaceholderText("Movie");seq.setPlaceholderText("Sequence");seq.setReadOnly(true);
  names->addWidget(new QLabel("Movie"),0,0);names->addWidget(new QLabel("Sequence"),0,1);
  names->addWidget(&film,1,0);names->addWidget(&seq,1,1);
  auto buttons=new QDialogButtonBox(QDialogButtonBox::Close);
  buttons->button(QDialogButtonBox::Close)->setText("Done");buttons->button(QDialogButtonBox::Close)->setObjectName("primary");
  connect(buttons,&QDialogButtonBox::rejected,settingsDialog,&QDialog::accept);
  layout->addWidget(buttons);
  connect(&sizeMode,&QComboBox::currentIndexChanged,this,[this](int mode){
   if((mode==3||mode==4||mode==7||mode==8)&&!cropChosen)scanBars();
   updateOptions();
  });
  connect(&border,&QSpinBox::valueChanged,this,[this]{cropChosen=true;updateOptions();});
  connect(scan,&QPushButton::clicked,this,[this]{scanBars();});
  connect(&codec,&QComboBox::currentIndexChanged,this,[this]{updateOptions();});
  updateOptions();
 }
 bool cropChosen=false;
 void showOptions(){
  stopReverse();player.pause();updateOptions();settingsDialog->exec();
 }

 QCheckBox *autoplay=nullptr;
 void fitSequence(){
  if(file.isEmpty())return;
  timeline.span=qMax(1,end-start);timeline.moveTo(start);
 }
 QListWidget* arrowList=nullptr;
 QImage visibleFrame(){
  if(view.image.isNull())return {};
  if(view.visibleMarks&&!view.preview.isNull())return view.preview;
  QImage result=view.image.convertToFormat(QImage::Format_ARGB32_Premultiplied);
  if(view.visibleMarks&&view.notes.value(view.frameKey).isArray()){
   QPainter p(&result);ReviewCanvas::paintMarks(p,QRectF(result.rect()),view.notes.value(view.frameKey).toArray());
  }
  return result;
 }
 QString frameName()const{
  return clean(QFileInfo(file).completeBaseName())+"_"+clockText(view.frameKey.toInt()).replace(':','-');
 }
 void desktopFrame(QString directory={}){
  if(view.image.isNull()||file.isEmpty())return;
  if(directory.isEmpty())directory=QStandardPaths::writableLocation(QStandardPaths::DesktopLocation);
  if(directory.isEmpty()||!QDir(directory).exists()){status.setText("Desktop unavailable");return;}
  auto image=visibleFrame();auto stem=QDir(directory).filePath(frameName());
  auto worker=QThread::create([this,image,stem]{
   QString msg="Could not write desktop PNG";
   for(int i=0;i<1000;i++){
    QFile f(stem+(i?"_"+QString::number(i):QString())+".png");
    if(!f.open(QIODevice::WriteOnly|QIODevice::NewOnly)){if(f.exists())continue;break;}
    QImageWriter writer(&f,"png");writer.setCompression(20);
    if(writer.write(image)&&f.flush())msg="Exported • "+f.fileName();
    else f.remove();
    break;
   }
   QMetaObject::invokeMethod(this,[this,msg]{status.setText(msg);},Qt::QueuedConnection);
  });
  worker->setParent(this);
  connect(worker,&QThread::finished,worker,&QObject::deleteLater);
  status.setText("Saving PNG…");worker->start();
 }
 QString reviewDir()const{return view.reviewRoot+"/"+view.frameKey;}
 void loadPreview(){
  view.preview=QImage();
  if(view.notes.value(view.frameKey).isObject())view.preview.load(reviewDir()+"/overlay.png");
 }
 void frameReview(){
  if(file.isEmpty()||view.image.isNull()||view.frameKey.isEmpty())return;
  stopReverse();player.pause();
  auto key=view.frameKey;
  QString editor=QCoreApplication::applicationDirPath()+"/Review/FrameReview.exe";
  if(!QFileInfo::exists(editor)||view.notes.value(key).isArray()){legacyReview();return;}
  QString dir=reviewDir();
  if(!QDir().mkpath(dir)){status.setText("Could not create review folder");return;}
  QString path=dir+"/"+frameName()+".png";
  QString sidecar=path+".review.json",overlay=dir+"/overlay.png";
  if(!QFileInfo::exists(path)){
   QSaveFile frame(path);
   if(!frame.open(QIODevice::WriteOnly)||!view.image.save(&frame,"PNG")||!frame.commit()){status.setText("Could not prepare review image");return;}
  }
  if(view.notes.value(key).isObject()){
   QSaveFile data(sidecar);auto bytes=QJsonDocument(view.notes.value(key).toObject()).toJson();
   if(!data.open(QIODevice::WriteOnly)||data.write(bytes)!=bytes.size()||!data.commit()){status.setText("Cannot write review notes");return;}
  }
  QProcess helper;QEventLoop wait;
  connect(&helper,&QProcess::finished,&wait,&QEventLoop::quit);
  connect(&helper,&QProcess::errorOccurred,&wait,&QEventLoop::quit);
  helper.setWorkingDirectory(dir);
  status.setText("Photo Lite Fast • Save notes with Ctrl+S, then close the review window");
  setEnabled(false);helper.start(editor,{QDir::toNativeSeparators(path)});
  if(helper.state()!=QProcess::NotRunning)wait.exec();
  setEnabled(true);view.setFocus();
  if(helper.exitStatus()!=QProcess::NormalExit||helper.exitCode()!=0||helper.error()==QProcess::FailedToStart){
   status.setText("Could not open Photo Lite Fast Review");return;
  }
  QFile data(sidecar);
  if(data.open(QIODevice::ReadOnly)){
   auto doc=QJsonDocument::fromJson(data.readAll());
   if(!doc.isObject()){status.setText("Cannot read saved notes");return;}
   view.notes[key]=doc.object();
   if(QFile::exists(path+".preview.png")){
    QFile::remove(overlay);QFile::rename(path+".preview.png",overlay);
   }
  }else if(!data.exists()){
   view.notes.remove(key);QFile::remove(overlay);
  }
  QFile::remove(path);
  view.visibleMarks=true;loadPreview();view.update();
  status.setText("Review closed");persist();
 }
 void legacyReview(){
  if(file.isEmpty()||view.image.isNull()||view.frameKey.isEmpty())return;
  stopReverse();player.pause();
  auto key=view.frameKey;
  FrameReview editor(this,view.image,view.notes.value(key).toArray(),clockText(key.toInt()));
  editor.exec();
  if(editor.canvas.marks.isEmpty())view.notes.remove(key);else view.notes[key]=editor.canvas.marks;
  view.visibleMarks=true;view.update();persist();view.setFocus();
 }
 void setGrid(bool enabled){
  shots.setWrapping(enabled);shots.setResizeMode(QListView::Adjust);
  shots.setVerticalScrollMode(QAbstractItemView::ScrollPerPixel);
  shots.setHorizontalScrollBarPolicy(enabled?Qt::ScrollBarAlwaysOff:Qt::ScrollBarAsNeeded);
  shots.setVerticalScrollBarPolicy(enabled?Qt::ScrollBarAsNeeded:Qt::ScrollBarAlwaysOff);
  shots.setFixedHeight(enabled?238:136);shots.doItemsLayout();
  if(shots.currentItem())shots.scrollToItem(shots.currentItem());
 }
 Monitor view;
 QVideoSink sink;
 QAudioOutput speaker;
 QPushButton loop;
 enum RepeatMode {Off,Sequence,Shot,Selection};
 RepeatMode repeatMode=Off;
 void drawRepeat(){
  bool on=repeatMode!=Off;
  loop.setChecked(on);
  QPixmap art(72,72);art.fill(Qt::transparent);
  QPainter p(&art);p.setRenderHint(QPainter::Antialiasing);p.scale(3,3);
  QColor ink(on?"#ffae49":"#d0d1d4");
  p.setPen(QPen(ink,1.9,Qt::SolidLine,Qt::RoundCap,Qt::RoundJoin));
  QPainterPath arrows;
  arrows.moveTo(3,12);arrows.lineTo(3,9);arrows.quadTo(3,5,7,5);arrows.lineTo(19,5);
  arrows.moveTo(16,2);arrows.lineTo(19,5);arrows.lineTo(16,8);
  arrows.moveTo(21,12);arrows.lineTo(21,15);arrows.quadTo(21,19,17,19);arrows.lineTo(5,19);
  arrows.moveTo(8,16);arrows.lineTo(5,19);arrows.lineTo(8,22);
  p.drawPath(arrows);
  if(repeatMode==Shot||repeatMode==Selection){
   QFont font("Segoe UI");font.setBold(true);font.setPixelSize(10);p.setFont(font);
   p.drawText(QRectF(6,5,12,14),Qt::AlignCenter,repeatMode==Shot?"1":"+");
  }
  p.end();loop.setIcon(QIcon(art));
  QString label=repeatMode==Shot?"Loop shot":repeatMode==Sequence?"Loop sequence":repeatMode==Selection?"Loop selection":"Loop off";
  loop.setAccessibleName(label);loop.setToolTip(label+" • R switches sequence / shot • Shift+R off");
 }
 void setRepeat(RepeatMode mode){
  repeatMode=mode;drawRepeat();
  if(mode==Off){
   once=true;
   if(refRows.isEmpty()&&!ranges.isEmpty()){ranges.clear();ranges.append(qMakePair(start,end));currentRange=0;}
   return;
  }
  if(file.isEmpty()||cuts.size()<2)return;
  int t=timeline.value();
  if(mode==Shot&&!refRows.isEmpty()&&currentRange<ranges.size()){
   auto r=ranges.at(currentRange);int row=refRows.at(currentRange);
   ranges={r};refRows={row};
  }else{
   refRows.clear();ranges.clear();
   if(mode==Shot){
    auto it=std::upper_bound(cuts.cbegin(),cuts.cend(),t);
    int i=qBound(0,int(it-cuts.cbegin())-1,int(cuts.size())-2);
    ranges.append(qMakePair(cuts[i],cuts[i+1]));
   }else ranges.append(qMakePair(start,end));
  }
  currentRange=0;once=false;
  if(player.isPlaying())review.start();else review.stop();
 }
 void cycleRepeat(){setRepeat(repeatMode==Sequence?Shot:Sequence);}

 QTimer review;
 QList<QPair<int,int>> ranges;
 int currentRange=0;
 QWidget panel;
 ReferenceList refs;
 bool once=false;
 void cancelReview(){
  once=false;review.stop();ranges.clear();refRows.clear();currentRange=0;
 }
 void appendRef(QString name,int a,int b,QJsonArray marks){
  auto item=new QListWidgetItem(name+"\n"+clockText(a)+" – "+clockText(b),&refs);
  item->setSizeHint(QSize(284,68));
  int row=int(cuts.indexOf(a));
  if(row>=0&&row<shots.count()&&shots.item(row)->data(Qt::UserRole).toInt()==a)item->setIcon(shots.item(row)->icon());
  QTimer::singleShot(0,this,[this]{sidePreview();});
  item->setData(Qt::UserRole,QJsonObject{{"name",name},{"in",a},{"out",b},{"cuts",marks}});
 }
 QComboBox groups;
 QPushButton *showRefs=nullptr;
 QJsonArray sessions;
 int active=0;
 bool restoring=false,markedIn=false,markedOut=false;
 QJsonObject snapshot(){
  QJsonArray marks,items;
  for(int c:cuts)if(c>start&&c<end)marks.append(c);
  for(int i=0;i<refs.count();++i)items.append(refs.item(i)->data(Qt::UserRole).toJsonObject());
  return {{"name",seq.text()},{"in",start},{"out",end},{"cuts",marks},{"references",items},{"detected",!shots.isHidden()},{"sensitivity",sensitivity.value()}};
 }
 QString cacheFile(){
  auto dir=QStandardPaths::writableLocation(QStandardPaths::AppLocalDataLocation)+"/Sequences";
  QDir().mkpath(dir);
  return dir+"/"+QString::fromLatin1(QCryptographicHash::hash(QFileInfo(file).absoluteFilePath().toUtf8(),QCryptographicHash::Sha256).toHex())+".json";
 }
 bool persist(QString path={}){
  if(restoring||file.isEmpty()||sessions.isEmpty())return true;
  sessions[active]=snapshot();
  if(path.isEmpty())path=cacheFile();
  QSaveFile dest(path);
  auto data=QJsonDocument(QJsonObject{{"movie",QFileInfo(file).fileName()},{"duration",duration},{"sequences",sessions},{"active",active},{"reviews",view.notes}}).toJson();
  if(!dest.open(QIODevice::WriteOnly)||dest.write(data)!=data.size()||!dest.commit()){
   status.setText("Could not save sequences • "+dest.errorString());return false;
  }
  return true;
 }
 void selectGroup(int i){
  if(i<0||i>=sessions.size())return;
  restoring=true;stopReverse();cancelReview();player.pause();active=i;
  QSignalBlocker block(groups);groups.clear();
  for(int j=0;j<sessions.size();j++)groups.addItem(j?sessions.at(j).toObject()["name"].toString():"Full movie / New sequence");
  groups.setCurrentIndex(i);
  auto o=sessions.at(i).toObject();
  seq.setText(o["name"].toString());start=o["in"].toInt();end=o["out"].toInt();
  sensitivity.setValue(o["sensitivity"].toInt(75));refs.clear();cuts.clear();
  for(auto v:o["cuts"].toArray())if(v.toInt()>start&&v.toInt()<end&&!cuts.contains(v.toInt()))cuts.append(v.toInt());
  for(auto v:o["references"].toArray()){
   auto r=v.toObject();int a=r["in"].toInt(-1),b=r["out"].toInt(-1);
   if(a>=0&&a<b&&b<=duration)appendRef(r["name"].toString(),a,b,r["cuts"].toArray());
  }
  markedIn=markedOut=false;seek(start);refresh(o["detected"].toBool()||cuts.size()>2);
  timeline.span=qMax(1,end-start);timeline.moveTo(start);
  restoring=false;
 }
 bool restore(QString path){
  QFile src(path);if(!src.open(QIODevice::ReadOnly))return false;
  auto obj=QJsonDocument::fromJson(src.readAll()).object();
  if(obj["movie"].toString()!=QFileInfo(file).fileName()||obj["duration"].toInt()!=duration)return false;
  auto entries=obj["sequences"].toArray();
  if(entries.isEmpty()&&obj["references"].isArray()){
   QJsonObject legacy{{"name","secuencia"},{"in",0},{"out",duration},{"references",obj["references"]}};
   entries.append(legacy);
  }
  if(entries.isEmpty())return false;
  for(auto v:entries){
   auto r=v.toObject();int a=r["in"].toInt(-1),b=r["out"].toInt(-1);
   if(a<0||a>=b||b>duration)return false;
  }
  if(obj["reviews"].isObject())view.notes=obj["reviews"].toObject();
  loadPreview();sessions=entries;selectGroup(qBound(0,obj["active"].toInt(),int(entries.size())-1));
  if(sessions.size()>1||refs.count())showRefs->setChecked(true);
  return true;
 }
 void nameSequence(){
  if(file.isEmpty())return;
  player.pause();stopReverse();bool ok=false;
  QString name=QInputDialog::getText(this,"Name Sequence","Sequence name",QLineEdit::Normal,QString("Sequence %1").arg(sessions.size()),&ok).trimmed();
  if(!ok||clean(name).isEmpty())return;
  if(groups.findText(name,Qt::MatchFixedString)>=0){status.setText("Sequence name already exists");return;}
  auto fresh=snapshot();fresh["name"]=name;fresh["references"]=QJsonArray{};
  if(active==0){
   auto master=sessions.at(0).toObject();master["in"]=0;master["out"]=duration;master["cuts"]=QJsonArray{};master["detected"]=false;
   sessions[0]=master;
  }else persist();
  sessions.append(fresh);selectGroup(int(sessions.size())-1);showRefs->setChecked(true);persist();
 }
 void choose(int i){
  if(file.isEmpty()||i<0||i>=sessions.size())return;
  persist();selectGroup(i);persist();
 }
 void listFile(bool saveList){
  if(file.isEmpty())return;
  auto path=saveList?QFileDialog::getSaveFileName(this,"Save sequences",directory("lists")+"/Sequences.json","Sequences (*.json)"):
    QFileDialog::getOpenFileName(this,"Load sequences",directory("lists"),"Sequences (*.json)");
  if(path.isEmpty())return;
  remember("lists",QFileInfo(path).absolutePath());
  if(saveList){if(persist(path))status.setText("Saved • "+path);return;}
  if(QMessageBox::question(this,"Load sequences","Replace this movie’s current sequences with the saved list?")!=QMessageBox::Yes)return;
  if(restore(path))persist();else status.setText("Invalid list or different movie");
 }
 bool discardRefs(){
  return persist()||QMessageBox::question(this,"Sequences","Save failed. Leave without saving?")==QMessageBox::Yes;
 }
 void playRefs(bool all,bool repeat=false){
  if(refs.count()==0||file.isEmpty())return;
  stopReverse();cancelReview();currentRange=0;
  for(int i=0;i<refs.count();i++){
   if(!all&&!refs.item(i)->isSelected())continue;
   auto r=refs.item(i)->data(Qt::UserRole).toJsonObject();
   ranges.append(qMakePair(r["in"].toInt(),r["out"].toInt()));
   refRows.append(i);
  }
  if(ranges.isEmpty()){status.setText("Select shots first");return;}
  repeatMode=repeat?(ranges.size()==1?Shot:Selection):Off;drawRepeat();
  once=!repeat;review.start();playRange();
 }
 QList<int> refRows;
 void playRange(){
  auto range=ranges.at(currentRange);
  if(!refRows.isEmpty()){
   auto item=refs.item(refRows.at(currentRange));refs.scrollToItem(item);
   status.setText(QString("Shot %1 / %2   •   ").arg(currentRange+1).arg(ranges.size())+item->data(Qt::UserRole).toJsonObject()["name"].toString());
  }
  timeline.follow(range.first);player.setPosition(range.first);player.play();
 }
 void forward(){
  if(file.isEmpty())return;
  stopReverse();
  if(ranges.isEmpty()&&repeatMode!=Off)setRepeat(repeatMode==Selection?Shot:repeatMode);
  if(ranges.isEmpty()){
   if(player.position()<start||player.position()>=end)player.setPosition(start);
   if(start>0||end<duration){ranges.append(qMakePair(start,end));currentRange=0;once=true;}
  }else{
   auto r=ranges.at(currentRange);
   if(player.position()<r.first||player.position()>=r.second)player.setPosition(r.first);
  }
  if(!ranges.isEmpty())review.start();
  player.play();
 }

 void closeEvent(QCloseEvent* event) override{
  if(!discardRefs()){event->ignore();return;}
  event->accept();
 }
 void setupRefs(){
  auto grid=new QGridLayout(&panel);grid->setContentsMargins(5,4,5,4);
  grid->addWidget(&groups,0,0,1,2);connect(&groups,&QComboBox::activated,this,[this](int i){choose(i);});
  panel.setFixedWidth(330);
  auto add=[&](int row,int col,QString label,auto fn){
   auto p=new QPushButton(label);grid->addWidget(p,row,col);connect(p,&QPushButton::clicked,this,fn);
  };
  refs.setIconSize({86,50});refs.setWordWrap(true);
  refs.setDragDropMode(QAbstractItemView::DropOnly);refs.setAcceptDrops(true);refs.viewport()->setAcceptDrops(true);
  refs.receive=[this](int i){
   if(busy||i<0||i+1>=cuts.size())return;
   int a=cuts[i],b=cuts[i+1];
   QTimer::singleShot(0,this,[this,a,b,i]{
    bool ok=false;
    QString name=QInputDialog::getText(this,"Add shot to Sequences","Shot name",QLineEdit::Normal,
     QString("Shot %1").arg(i+1,4,10,QChar('0')),&ok).trimmed();
    if(!ok||name.isEmpty())return;
    appendRef(name,a,b,QJsonArray{});
    refs.setCurrentRow(refs.count()-1,QItemSelectionModel::ClearAndSelect);
    refs.scrollToBottom();status.setText("Added shot");persist();
   });
  };
  refs.setSelectionMode(QAbstractItemView::ExtendedSelection);
  refs.setStyleSheet("QListWidget::item{padding:7px;border-bottom:1px solid #272729}");
  grid->addWidget(&refs,1,0,1,2);
  grid->addWidget(new QLabel("Drop a shot here"),2,0);
  add(2,1,"Rename",[this]{
   auto item=refs.currentItem();if(!item)return;
   auto r=item->data(Qt::UserRole).toJsonObject();bool ok=false;
   auto name=QInputDialog::getText(this,"Rename shot","Name",QLineEdit::Normal,r["name"].toString(),&ok).trimmed();
   if(!ok||name.isEmpty())return;
   r["name"]=name;item->setData(Qt::UserRole,r);
   item->setText(name+"\n"+clockText(r["in"].toInt())+" – "+clockText(r["out"].toInt()));persist();
  });
  add(3,0,"Play all",[this]{playRefs(true);});
  add(3,1,"Play selected",[this]{playRefs(false);});
  add(4,0,"Save list",[this]{listFile(true);});
  add(4,1,"Load list",[this]{listFile(false);});
  add(5,0,"Remove",[this]{cancelReview();qDeleteAll(refs.selectedItems());persist();});
  add(5,1,"Full movie",[this]{choose(0);});
  add(6,0,"Loop selected",[this]{playRefs(false,true);});
  auto exportSide=new QPushButton("Export MP4");grid->addWidget(exportSide,6,1);exportMenu(exportSide,true);
  autoplay=new QCheckBox("Autoplay");autoplay->setChecked(true);
  autoplay->setToolTip("Play a shot on click. Ctrl or Shift selects several.");
  grid->addWidget(autoplay,7,0,1,2);
  connect(&refs,&QListWidget::itemClicked,this,[this](QListWidgetItem* item){
   arrowList=&refs;
   if(QApplication::keyboardModifiers()&(Qt::ControlModifier|Qt::ShiftModifier))return;
   if(autoplay->isChecked()||player.isPlaying()||reverse.isActive())playRefs(false,repeatMode!=Off);
   else cueReference(refs.row(item));
  });
  panel.hide();
 }
 void startReview(){
  once=false;refRows.clear();
  ranges.clear();currentRange=0;
  if(busy||file.isEmpty()||cuts.size()<2)return;
  for(int i=0;i<shots.count();i++)if(shots.item(i)->isSelected()){
   if(!ranges.isEmpty()&&ranges.last().second==cuts[i])ranges.last().second=cuts[i+1];
   else ranges.append(qMakePair(cuts[i],cuts[i+1]));
  }
  if(ranges.isEmpty())ranges.append(qMakePair(start,end));
  repeatMode=shots.selectedItems().isEmpty()?Sequence:shots.selectedItems().size()==1?Shot:Selection;
  drawRepeat();review.start();player.setPosition(ranges.first().first);player.play();
 }
 void advanceReview(){
  if(ranges.isEmpty()||busy)return;
  bool eof=player.mediaStatus()==QMediaPlayer::EndOfMedia;
  if(!eof&&(!player.isPlaying()||player.position()<ranges[currentRange].second))return;
  if(once&&currentRange+1>=ranges.size()){
   bool fromRefs=!refRows.isEmpty();int stopAt=ranges.last().second;
   player.pause();cancelReview();if(fromRefs)status.setText("End of selected shots");
   if(stopAt<duration)seek(nearestFrame(qRound(stopAt-1000./fps)));
   return;
  }
  currentRange=(currentRange+1)%ranges.size();
  playRange();
 }
 QMediaPlayer player;
 Timeline timeline;
 QLabel info,status,title;
 ShotStrip shots;
 QLineEdit film,seq;
 QComboBox codec,quality,sizeMode;
 QCheckBox audio{"Audio"},gpu{"NVENC"};
 QSlider sensitivity{Qt::Horizontal};QSpinBox handles;
 QProcess proc,thumb,side;
 void sidePreview(){
  if(file.isEmpty()||busy||side.state()!=QProcess::NotRunning)return;
  int t=-1;
  for(int i=0;i<refs.count();i++){
   auto item=refs.item(i);
   if(item->icon().isNull()&&!item->data(Qt::UserRole+1).toBool()){int key=item->data(Qt::UserRole).toJsonObject()["in"].toInt();
    if(auto pix=thumbnails.object(key)){item->setIcon(QIcon(*pix));continue;}
    t=key;break;}
  }
  if(t<0)return;
  auto source=file;
  side.disconnect(this);
  connect(&side,&QProcess::finished,this,[this,t,source]{
   auto bytes=side.readAllStandardOutput();QPixmap pix;
   if(file==source){
    if(pix.loadFromData(bytes))thumbnails.insert(t,new QPixmap(pix));
    for(int i=0;i<refs.count();i++){
     auto item=refs.item(i);if(item->data(Qt::UserRole).toJsonObject()["in"].toInt()!=t)continue;
     if(!pix.isNull())item->setIcon(QIcon(pix));else item->setData(Qt::UserRole+1,true);
    }
   }
   QTimer::singleShot(0,this,[this]{sidePreview();});
  });
  side.start(exe("ffmpeg"),{"-v","error","-ss",boundary(t),"-i",source,"-frames:v","1","-vf","scale=172:-2","-c:v","mjpeg","-f","image2pipe","-"});
 }
 QPushButton stop{"Stop"};
 QString file,folder,tmp,out;
 QStringList color;
 QList<int> cuts;
 int start=0,end=0,duration=0,index=0;
 double fps=24,originMs=0;
 QMap<int,qint64> videoPTS;
 QCache<int,QPixmap> thumbnails{1200};
 int pendingSeek=-1;
 int nearestFrame(int ms)const{
  auto it=videoPTS.lowerBound(ms);
  int closest=-1;
  if(it!=videoPTS.cend())closest=it.key();
  if(it!=videoPTS.cbegin()){
   --it;if(closest<0||ms-it.key()<=closest-ms)closest=it.key();
  }
  if(closest>=0&&std::abs(ms-closest)<=500./fps+1)return closest;
  return qBound(0,qRound(originMs+qMax<qint64>(0,qRound64((ms-originMs)*fps/1000.))*1000./fps),duration);
 }
 int currentFrameMs()const{
  int t=timeline.value();
  if(pendingSeek<0&&!view.frameKey.isEmpty()&&std::abs(view.frameKey.toInt()-t)<1500./fps)t=view.frameKey.toInt();
  return nearestFrame(t);
 }
 QString exportRate="24";
 bool busy=false,hdr=false;
 int generation=0;
 QString exe(QString name){return QCoreApplication::applicationDirPath()+"/media/"+name+".exe";}
 void lock(bool b){
  busy=b;if(!b)QTimer::singleShot(0,this,[this]{sidePreview();});transport.setEnabled(!b);header.setEnabled(!b); controls.setEnabled(!b);stop.setVisible(b);timeline.setEnabled(!b);shots.setEnabled(!b);
  panel.setEnabled(!b);if(b){stopReverse();cancelReview();player.pause();++generation;thumb.kill();}
 }
 void finish(QString msg){
  if(exporting){
   exporting=false;
   if(msg.startsWith("Done")||msg.startsWith("Exported")){
    progress.setValue(100);percent.setText("100%");
    QTimer::singleShot(1800,this,[this]{if(!exporting){progress.hide();percent.hide();}});
   }else {progress.hide();percent.hide();}
  }
  staging.reset();tmp.clear();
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
  if(exporting&&program=="ffmpeg"){
   progressBuffer.clear();
   args=QStringList{"-nostats","-stats_period","0.2","-progress","pipe:1"}+args;
   connect(&proc,&QProcess::readyReadStandardOutput,this,[this]{
    progressBuffer+=proc.readAllStandardOutput();
    int pos;
    while((pos=progressBuffer.indexOf('\n'))>=0){
     auto line=progressBuffer.left(pos).trimmed();progressBuffer.remove(0,pos+1);
     if(line.startsWith("out_time_us="))report(qMax<qint64>(0,line.mid(12).toLongLong()/1000));
    }
   });
  }
  proc.start(exe(program),args);
 }
 void seek(int t){stopReverse();cancelReview();timeline.follow(t);player.pause();timeline.setValue(t);pendingSeek=timeline.value();player.setPosition(timeline.value());}
 void preview(int row,int id){
  if(id!=generation)return;
  while(row<shots.count()){
   auto pix=thumbnails.object(cuts[row]);if(!pix)break;
   shots.item(row++)->setIcon(QIcon(*pix));
  }
  if(row>=shots.count())return;
  if(thumb.state()!=QProcess::NotRunning){QTimer::singleShot(50,this,[=]{preview(row,id);});return;}
  thumb.disconnect(this);
  connect(&thumb,&QProcess::finished,this,[=]{
   QByteArray data=thumb.readAllStandardOutput();
   if(id!=generation)return;
   QPixmap pix;if(pix.loadFromData(data)){thumbnails.insert(cuts[row],new QPixmap(pix));shots.item(row)->setIcon(QIcon(pix));}
   preview(row+1,id);
  });
  thumb.start(exe("ffmpeg"),{"-v","error","-ss",boundary(cuts[row]),"-i",file,"-frames:v","1","-vf","scale=144:-2","-c:v","mjpeg","-f","image2pipe","-"});
 }
 void refresh(bool pics=true){
  cancelReview();
  cuts.removeIf([&](int n){return n<=start||n>=end;});
  cuts<<start<<end;std::sort(cuts.begin(),cuts.end());
  arrowList=nullptr;
  shots.setVisible(pics);timeline.marks=cuts;timeline.update();shots.clear();
  for(int i=1;i<cuts.size();++i){
   auto item=new QListWidgetItem(QString("#%1   %2 s").arg(i,4,10,QChar('0')).arg(seconds(cuts[i]-cuts[i-1])),&shots);
   item->setData(Qt::UserRole+1,seconds(cuts[i]-cuts[i-1])+" s");
   item->setData(Qt::UserRole,cuts[i-1]);item->setToolTip(clockText(cuts[i-1])+" - "+clockText(cuts[i]));
  }
  ++generation;thumb.kill();
  if(pics)preview(0,generation);
  status.setText(QString("IN  %1     OUT  %2      •      %3 shots      %4").arg(clockText(start),clockText(end)).arg(shots.count()).arg(hdr?"HDR • HEVC only":""));persist();
 }
 void open(QString path){
  if(busy||path.isEmpty()||!discardRefs())return;view.notes=QJsonObject{};view.frameKey.clear();view.preview=QImage();arrowList=nullptr;refs.clear();sessions=QJsonArray{};groups.clear();active=0;markedIn=markedOut=false;
  lock(true);videoPTS.clear();thumbnails.clear();pendingSeek=-1;file.clear();shots.clear();player.setSource({});view.clear("Reading video…");status.setText("Reading video…");
  run("ffprobe",{"-v","error","-select_streams","v:0","-show_streams","-show_format","-of","json",path},[=](bool ok,QByteArray data,QString err){
   auto obj=QJsonDocument::fromJson(data).object();
   auto v=obj["streams"].toArray().at(0).toObject();
   duration=qRound(obj["format"].toObject()["duration"].toString().toDouble()*1000);
   if(!ok||v.isEmpty()||duration<=0){finish(err.isEmpty()?"Cannot read video or duration":err.left(300));return;}
   auto rate=v["avg_frame_rate"].toString().split('/');
   fps=rate.value(0).toDouble()/rate.value(1).toDouble();
   if(!std::isfinite(fps)||fps<1||fps>500){fps=24;exportRate="24";}
   else exportRate=v["avg_frame_rate"].toString();
   bool vok=false,fok=false;
   double vs=v["start_time"].toString().toDouble(&vok);
   double fs=obj["format"].toObject()["start_time"].toString().toDouble(&fok);
   originMs=vok&&fok?qMax(0.,(vs-fs)*1000.):0.;
   color.clear();
   for(QString k:QStringList{"color_range","color_space","color_transfer","color_primaries"}){
    auto val=v[k].toString();
    if(!val.isEmpty()&&val!="unknown"&&val!="reserved")
     color<<(k=="color_space"?"-colorspace":k=="color_transfer"?"-color_trc":"-"+k)<<val;
   }
   hdr=color.contains("smpte2084")||color.contains("arib-std-b67")||data.contains("DOVI configuration");
   sourceW=v["width"].toInt();sourceH=v["height"].toInt();
   auto parts=v["sample_aspect_ratio"].toString().split(':');
   sar=parts.value(0).toDouble()/parts.value(1).toDouble();
   if(!std::isfinite(sar)||sar<=0)sar=1;
   for(auto sideData:v["side_data_list"].toArray()){
    if(std::abs(sideData.toObject()["rotation"].toInt())%180==90){std::swap(sourceW,sourceH);sar=1./sar;break;}
   }
   view.formatLabel=dimensions({sourceW,sourceH})+"   "+QString::number(fps,'g',6)+" fps";
   border.setMaximum(qMax(0,sourceH/2-1));border.setValue(0);cropChosen=false;
   sizeMode.setCurrentIndex(0);
   codec.setCurrentIndex(hdr?1:0);updateOptions();
   remember("movie",QFileInfo(path).absolutePath());
   file=path;view.reviewRoot=cacheFile()+".frames";title.setText(QFileInfo(file).fileName());film.setText(QFileInfo(path).completeBaseName());seq.setText("secuencia");
   start=0;end=duration;cuts.clear();timeline.setRange(0,end);timeline.fit();timeline.setValue(0);
   view.clear("Opening video…");
   player.setSource(QUrl::fromLocalFile(file));player.play();
   QTimer::singleShot(10000,this,[this,path]{
    if(file==path&&view.image.isNull()&&view.message=="Opening video…")
     view.clear("No frame received. Check the video track or try another MKV.");
   });
   lock(false);
   if(!restore(cacheFile())){
    sessions.append(QJsonObject{{"name","secuencia"},{"in",0},{"out",duration}});
    selectGroup(0);player.play();
   }
  });
 }
 void detect(){
  if(file.isEmpty())return;
  lock(true);status.setText("Detecting cuts…");
  QString filter="scale=320:-2,format=yuv420p,settb=AVTB,scdet=t=100,metadata=mode=print:file=-";
  const double threshold=(100-sensitivity.value())*.235;
  auto pictures=std::make_shared<QTemporaryDir>();
  QStringList args={"-v","error","-copyts","-start_at_zero","-ss",boundary(start),"-t",seconds(end-start+2),"-i",file,"-map","0:v:0","-an"};
  if(pictures->isValid()){
   // Keep any possible cut. Scoring still runs on every frame.
   filter+=",metadata=mode=select:key=lavfi.scd.score:function=greater:value="+QString::number(threshold*.55-.001,'f',5)+",scale=172:-2,format=yuvj420p";
   args<<"-vf"<<filter<<"-fps_mode"<<"passthrough"<<"-enc_time_base"<<"1:1000"<<"-c:v"<<"mjpeg"<<"-frame_pts"<<"1"<<pictures->filePath("%d.jpg");
  }else args<<"-vf"<<filter<<"-f"<<"null"<<"-";
  run("ffmpeg",args,[this,pictures,threshold](bool ok,QByteArray data,QString err){
   if(!ok){finish(err);return;}
   QString s=QString::fromUtf8(data);
   QRegularExpression re(R"(pts:\s*(-?\d+)[^\n]*\n\s*lavfi\.scd\.mafd=([\d.]+)\s+lavfi\.scd\.score=([\d.]+))");
   auto it=re.globalMatch(s);
   struct Sample{int t;double diff,score;};
   QList<Sample> frames;
   while(it.hasNext()){
    auto m=it.next();
    auto us=m.captured(1).toLongLong();int ms=qRound(us/1000.);
    videoPTS.insert(ms,us);
    frames.append(Sample{ms,m.captured(2).toDouble(),m.captured(3).toDouble()});
   }
   if(frames.isEmpty()){finish("No frame timestamps found • previous cuts kept");return;}

   cuts.clear();
   for(int i=1;i<frames.size();++i){
    auto f=frames[i];if(f.t<=start||f.t>=end)continue;
    double avg=0;int n=0;
    for(int j=qMax(1,i-4);j<=qMin(int(frames.size())-1,i+4);++j)
     if(j!=i){avg+=frames[j].diff;++n;}
    avg/=qMax(1,n);
    if(f.score>=threshold+avg*.38||(f.score>=threshold*.55&&f.diff>4.5*avg+1)){
     if(cuts.isEmpty()||cuts.last()<f.t){
      cuts.append(f.t);
      if(pictures->isValid()){
       QPixmap pix(pictures->filePath(QString::number(f.t)+".jpg"));
       if(!pix.isNull())thumbnails.insert(f.t,new QPixmap(pix));
      }
     }
    }
   }
   pictures->remove();
   lock(false);refresh();
  });
 }
 QList<QPair<int,int>> jobs;
 QList<int> refNumbers;
 bool refExport=false;
 QString boundary(int ms)const{
  // OUT is the first excluded picture. Use decoded PTS, or allow for integer-ms rounding.
  return QString::number(qMax<qint64>(0,videoPTS.value(ms,ms*1000LL-500))/1e6,'f',6);
 }

 enum ExportMode {SelectedFiles,AllFiles,OneVideo};
 std::unique_ptr<QTemporaryDir> staging;
 QString editPath;
 void exportMenu(QPushButton *button,bool sideList){
  auto menu=new QMenu(button);
  auto selected=menu->addAction("Selected shots  ·  Separate MP4s",[this,sideList]{save(sideList,SelectedFiles);});
  auto all=menu->addAction("All shots  ·  Separate MP4s",[this,sideList]{save(sideList,AllFiles);});
  menu->addSeparator();
  auto edit=menu->addAction("All shots  ·  One MP4",[this,sideList]{save(sideList,OneVideo);});
  connect(menu,&QMenu::aboutToShow,this,[=]{
   auto &list=sideList?static_cast<QListWidget&>(refs):static_cast<QListWidget&>(shots);
   bool available=!busy&&!file.isEmpty()&&list.count()>0;
   selected->setEnabled(available&&!list.selectedItems().isEmpty());
   all->setEnabled(available);edit->setEnabled(available);
  });
  menu->addSeparator();menu->addAction("Export settings…",[this]{showOptions();});
  button->setMenu(menu);
  button->setToolTip(sideList?"Export shots in the Sequences panel, in list order":"Export shots from the active timeline, in movie order");
 }
 void plan(bool sideList,ExportMode mode){
  jobs.clear();refNumbers.clear();refExport=sideList;
  auto &list=sideList?static_cast<QListWidget&>(refs):static_cast<QListWidget&>(shots);
  for(int i=0;i<list.count();++i){
   if(mode==SelectedFiles&&!list.item(i)->isSelected())continue;
   refNumbers.append(i+1);
   if(sideList){
    auto r=list.item(i)->data(Qt::UserRole).toJsonObject();
    jobs.append(qMakePair(r["in"].toInt(),r["out"].toInt()));
   }else jobs.append(qMakePair(cuts.at(i),cuts.at(i+1)));
  }
 }
 void assemble(){
  QFile list(staging->filePath("edit.ffconcat"));
  if(!list.open(QIODevice::WriteOnly)){finish(list.errorString());return;}
  for(int i=0;i<jobs.size();i++)list.write("file 'part"+QByteArray::number(i)+".mov'\n");
  if(!list.flush()){finish(list.errorString());return;}
  list.close();tmp=staging->filePath("output.mp4");
  QStringList args={"-v","error","-n","-f","concat","-safe","1","-i",list.fileName(),"-map","0:v:0","-c:v","copy","-tag:v",codec.currentIndex()?"hvc1":"avc1"};
  if(audio.isChecked())args<<"-map"<<"0:a:0?"<<"-c:a"<<"aac"<<"-b:a"<<"160k";
  args<<"-movflags"<<"+faststart"<<tmp;
  joining=true;report(0);status.setText("Joining shots…");
  run("ffmpeg",args,[this](bool ok,QByteArray,QString err){
   if(!ok){finish(err.right(160));return;}
   if(!QFile::rename(tmp,editPath)){finish("Could not save • "+editPath);return;}
   tmp.clear();finish("Exported • "+editPath);
  });
 }
 void beginEdit(QString path){
  editPath=path;
  if(QFile::exists(path)){status.setText("Already exists • "+path);return;}
  staging=std::make_unique<QTemporaryDir>(QFileInfo(path).absolutePath()+"/.sfc-XXXXXX");
  if(!staging->isValid()){finish("Cannot create temporary edit folder");return;}
  lock(true);index=0;beginProgress();encode(gpu.isChecked());
 }
 void encode(bool hw){
  if(staging&&index>=jobs.size()){assemble();return;}
  if(index>=jobs.size()){finish(QString("Done • %1 MP4 files in ").arg(index)+folder);return;}
  int pad=staging?0:qRound(handles.value()*1000./fps);
  int a=qMax(0,jobs[index].first-pad),b=qMin(duration,jobs[index].second+pad);
  if(std::abs(fps-24000./1001)<.0001){
   a=nearestFrame(a);
   if(b<duration)b=nearestFrame(b);
  }
  QString base=folder+"/"+clean(film.text())+"_"+clean(seq.text())+(refExport?"_ref_":"_toma_")+QString::number(refNumbers[index]).rightJustified(4,'0');
  out=base+".mp4";tmp=base+"."+QUuid::createUuid().toString(QUuid::Id128)+".mp4";
  if(staging){out=staging->filePath("part"+QString::number(index)+".mov");tmp=staging->filePath("encoding.mov");}
  if(QFile::exists(out)){finish("Already exists • "+out);return;}
  bool hevc=codec.currentIndex()==1;
  QString q=QString::number((hevc?17:15)+quality.currentIndex()*3);
  int offset=qMax(0,a-1000);
  QStringList args={"-v","error","-n","-copyts","-start_at_zero","-ss",seconds(offset),"-t",seconds(b-offset+100),"-i",file,"-map","0:v:0"};
  if(audio.isChecked()){
   QString af="atrim=start="+seconds(a)+":end="+seconds(b)+",asetpts=PTS-"+seconds(a)+"/TB";
   if(std::abs(fps-24000./1001)<.0001){
    // 48 kHz has exactly 2002 samples per frame at 24000/1001.
    auto count=qRound64((b-originMs)*fps/1000.)-qMax<qint64>(0,qRound64((a-originMs)*fps/1000.));
    if(count>0)af+=",aresample=48000:async=1:first_pts=0,apad,atrim=end_sample="+QString::number(count*2002);
    args<<"-movie_timescale"<<"48000";
   }
   args<<"-map"<<"0:a:0?"<<"-af"<<af<<"-ac"<<"2";
   if(staging)args<<"-c:a"<<"pcm_s16le";else args<<"-c:a"<<"aac"<<"-b:a"<<"160k";
  }
  QString filter=layoutForExport().filter;
  filter="settb=AVTB,trim=start="+boundary(a)+":end="+boundary(b)+",setpts=PTS-STARTPTS,"+filter;
  args<<"-r"<<exportRate<<"-fps_mode"<<"cfr"<<"-vf"<<filter
      <<"-pix_fmt"<<(hevc?(hw?"p010le":"yuv420p10le"):"yuv420p")<<"-c:v";
  if(hw)args<<(hevc?"hevc_nvenc":"h264_nvenc")<<"-preset"<<"p6"<<"-rc"<<"vbr"<<"-cq"<<q<<"-b:v"<<"0"<<"-spatial-aq"<<"1";
  else args<<(hevc?"libx265":"libx264")<<"-preset"<<"medium"<<"-crf"<<q;
  args<<"-tag:v"<<(hevc?"hvc1":"avc1")<<color<<"-movflags"<<"+faststart"<<tmp;
  status.setText(QString("Exporting %1 / %2 • %3").arg(index+1).arg(jobs.size()).arg(hw?"NVENC":"CPU"));
  run("ffmpeg",args,[=](bool ok,QByteArray,QString err){
   if(!ok){QFile::remove(tmp);if(hw){gpu.setChecked(false);if(staging){staging.reset();beginEdit(editPath);}else encode(false);}else finish(err.right(160));return;}
   if(!QFile::rename(tmp,out)){finish("Cannot rename "+tmp);return;}
   doneMs+=b-a;report(0);tmp.clear();++index;encode(gpu.isChecked());
  });
 }
 void save(bool sideList,ExportMode mode){
  if(file.isEmpty()||clean(film.text()).isEmpty()||clean(seq.text()).isEmpty())return;
  plan(sideList,mode);
  if(jobs.isEmpty()){status.setText("Select shots to export");return;}
  if(hdr&&codec.currentIndex()==0){QMessageBox::warning(this,"HDR","Choose HEVC 10-bit to retain HDR. SDR conversion changes the image.");return;}
  if(hdr&&QMessageBox::question(this,"HDR","HDR playback requires compatible equipment. Dolby Vision, HDR10+ and mastering metadata may be lost. Continue?")!=QMessageBox::Yes)return;
  if(mode==OneVideo){
   auto initial=directory("export")+"/"+clean(film.text())+"_"+clean(seq.text())+(sideList?"_edit.mp4":"_sequence.mp4");
   auto path=QFileDialog::getSaveFileName(this,"Export sequence as one video",initial,"MP4 (*.mp4)",nullptr,QFileDialog::DontConfirmOverwrite);
   if(path.isEmpty())return;
   if(!path.endsWith(".mp4",Qt::CaseInsensitive))path+=".mp4";
   remember("export",QFileInfo(path).absolutePath());beginEdit(path);return;
  }
  folder=QFileDialog::getExistingDirectory(this,"Export shots",directory("export"));
  if(folder.isEmpty())return;
  remember("export",folder);
  lock(true);index=0;beginProgress();encode(gpu.isChecked());
 }
 void edit(int action){
  if(file.isEmpty())return;
  int t=currentFrameMs();
  if(action<=1){
   player.pause();stopReverse();
   if(active>0){
    persist();auto draft=sessions.at(0).toObject();draft["in"]=0;draft["out"]=duration;draft["detected"]=false;draft["cuts"]=QJsonArray{};sessions[0]=draft;
    selectGroup(0);seek(t);
   }
  }
  if(action==0&&t<duration){if(t>=end)end=duration;start=t;} if(action==0&&t<duration)markedIn=true;
  if(action==1&&t>start)end=t; if(action==1&&t>start)markedOut=true;
  if(action>=2){player.pause();stopReverse();}
  if(action==2){
   if(t<=start||t>=end||cuts.contains(t)){status.setText("Split inside a shot, away from a cut");return;}
   cuts<<t;
  }
  if(action==3&&shots.selectedItems().size()>1){
   QList<int> selected;for(auto item:shots.selectedItems())selected<<shots.row(item);
   std::sort(selected.begin(),selected.end());
   if(selected.last()-selected.first()+1!=selected.size()){status.setText("Merge • select consecutive shots with Shift");return;}
   int first=selected.first();
   for(int i=selected.last();i>first;--i)cuts.removeAt(i);
   refresh();shots.setCurrentRow(first,QItemSelectionModel::ClearAndSelect);return;
  }
  if(action>=3){
   int i=shots.currentRow();
   if(i<=0){status.setText("Select shot 2 or later to edit its starting cut");return;}
   if(action==3)cuts.removeAt(i);
   else if(t>cuts[i-1]&&t<cuts[i+1])cuts[i]=t;
   else return;
  }
  refresh(action>1);
  if(action==2)shots.setCurrentRow(int(cuts.indexOf(t)),QItemSelectionModel::ClearAndSelect);
  if(markedIn&&markedOut){markedOut=false;nameSequence();}
 }
 ~Window() override{
  qApp->removeEventFilter(this);refreshTransport={};stopReverse();review.stop();
  for(auto thread:findChildren<QThread*>(QString(),Qt::FindDirectChildrenOnly))thread->wait();
  for(auto obj:findChildren<QObject*>())obj->disconnect(this);
  player.stop();player.setVideoSink(nullptr);player.setAudioOutput(nullptr);
  for(auto p:{&proc,&thumb,&side})if(p->state()!=QProcess::NotRunning){p->kill();p->waitForFinished(2000);}
 }
 Window(){
  setWindowIcon(QApplication::windowIcon());
  setWindowTitle("SequenceFastCut   /   0.10.1");resize(1180,740);setAcceptDrops(true);
  setStyleSheet(R"(
  QWidget{background:#313131;color:#d7d7d7;font:9pt 'Segoe UI'}
  QLabel{background:transparent;color:#c6c6c6}
  QPushButton,QLineEdit,QSpinBox,QComboBox{background:#434343;border:1px solid #212121;border-radius:3px;min-height:18px;padding:3px 9px}
  QPushButton{background:qlineargradient(x1:0,y1:0,x2:0,y2:1,stop:0 #4d4d4d,stop:1 #424242);color:#e0e0e0}
  QPushButton:hover,QComboBox:hover{background:#565656;border-color:#171717;color:white}
  QPushButton:focus{border-color:#797979}
  QPushButton:pressed{background:#252525;border-color:#171717}
  QPushButton:checked,QPushButton[playing="true"]{background:#55432f;color:#ffb553;border-color:#bc843e}
  QPushButton#mute:checked{background:#754521;color:#ffce84;border-color:#e5973f}
  QPushButton[compact="true"]{padding:0px;border-radius:2px}
  QPushButton[edge="true"]{color:#ff6762;font:600 10pt 'Segoe UI'}
  QPushButton#primary{background:#49555a;border-color:#1c2529;color:#d1f2fc}
  QPushButton#primary:hover{background:#586c73;border-color:#73b6d4}
  QPushButton#primary:pressed{background:#263a40}
  QPushButton:disabled,QComboBox:disabled{color:#888;background:#363636;border-color:#2c2c2c}
  QLineEdit,QSpinBox{background:#242424;border-color:#1a1a1a;selection-background-color:#875727}
  QCheckBox::indicator{width:12px;height:12px;border-radius:2px;background:#222;border:1px solid #161616}
  QCheckBox::indicator:checked{background:#e49b45;border:2px solid #563e24;width:10px;height:10px}
  QListWidget{background:#232323;border:1px solid #1d1d1d;outline:0}
  QListWidget::item:selected{background:#594530;color:#ffe4c2;border:1px solid #d38a36}
  QLabel#frameReadout{font:600 10pt 'Consolas';color:#ffad4a;background:#292929;border:1px solid #222;border-radius:2px}
  QSlider::groove:horizontal{background:#1d1d1d;height:4px}
  QSlider::sub-page:horizontal{background:#868686}
  QSlider::handle:horizontal{background:#dedede;width:7px;margin:-5px 0;border-radius:1px}
  QSlider::handle:horizontal:hover{background:#ffb051}
  QProgressBar{background:#242424;border:none;border-radius:2px}
  QProgressBar::chunk{background:#5abeda;border-radius:2px}
  QMenu,QComboBox QAbstractItemView{background:#383838;color:#e1e1e1;border:1px solid #171717;padding:3px;outline:0;selection-background-color:#655038}
  QMenu::item{padding:5px 22px 5px 13px}
  QMenu::item:selected{background:#655038;color:#ffcb8d}
  QMenu::item:disabled{color:#888}
  QMenu::separator{height:1px;background:#232323;margin:4px}
  QDialog QComboBox,QDialog QSpinBox,QDialog QLineEdit{padding:5px 8px}
  QDialog QLineEdit:focus,QDialog QComboBox:focus,QDialog QSpinBox:focus{border-color:#d79442}
  QDialog QPushButton{padding:5px 12px}
  QScrollBar:horizontal{height:10px;background:#202020}
  QScrollBar::handle:horizontal{background:#565656;min-width:24px}
  )");
  auto dark=reinterpret_cast<long (__stdcall *)(void*,unsigned long,const void*,unsigned long)>(QLibrary::resolve("dwmapi","DwmSetWindowAttribute"));
  int yes=1;if(dark)dark(reinterpret_cast<void*>(winId()),20,&yes,sizeof(yes));
  auto root=new QVBoxLayout(this);root->setContentsMargins(6,3,6,4);root->setSpacing(4);
  auto top=new QGridLayout(&header);top->setContentsMargins(0,1,0,2);
  top->setColumnStretch(0,1);top->setColumnStretch(2,1);top->setColumnMinimumWidth(2,236);
  auto browse=viewerButton("Open video",Glyph::Open);
  auto full=viewerButton("Full screen • Esc to exit",Glyph::Full);
  auto left=new QHBoxLayout;left->setSpacing(2);left->addWidget(browse);
  showRefs=new QPushButton("Sequences");showRefs->setCheckable(true);left->addWidget(showRefs);
  auto pencil=viewerButton("Review in Photo Lite Fast [M]",Glyph::Pencil);
  auto exportFrame=viewerButton("Save visible PNG to Desktop",Glyph::Snapshot);
  connect(pencil,&QPushButton::clicked,this,[this]{frameReview();});
  connect(exportFrame,&QPushButton::clicked,this,[this]{desktopFrame();});
  left->addWidget(pencil);left->addWidget(exportFrame);left->addStretch();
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
   if(!ranges.isEmpty()&&frame.startTime()>=0){
    auto range=ranges.at(currentRange);
    auto t=(frame.startTime()+500)/1000;
    if(t<range.first||t>=range.second)return;
   }
   auto img=frame.toImage();
   if(img.isNull()){view.clear("Could not convert video frame");return;}
   if(player.isPlaying()||frame.startTime()<0||std::abs(frame.startTime()/1000.-pendingSeek)<500./fps+1)pendingSeek=-1;
   view.image=img;
   view.frameKey=QString::number(frame.startTime()>=0?(frame.startTime()+500)/1000:player.position());loadPreview();
   view.update();
  });
  connect(&player,&QMediaPlayer::errorOccurred,this,[this](QMediaPlayer::Error,QString reason){
   if(file.isEmpty())return;
   view.clear("Playback error • "+reason);status.setText(reason.left(140));
  });
  connect(&player,&QMediaPlayer::mediaStatusChanged,this,[this](QMediaPlayer::MediaStatus st){
   if(st==QMediaPlayer::LoadedMedia&&!player.hasVideo()&&!file.isEmpty())view.clear("No playable video track found");
  });
  player.setAudioOutput(&speaker);
  auto middle=new QHBoxLayout;root->addLayout(middle,1);auto cinema=new QVBoxLayout;cinema->setSpacing(3);middle->addLayout(cinema,1);
  cinema->addWidget(&view,1);cinema->addWidget(&timeline);cinema->addWidget(&transport);setupRefs();middle->addWidget(&panel);
  auto rows=new QVBoxLayout(&controls);rows->setContentsMargins(0,0,0,0);
  auto bar=new QHBoxLayout(&transport);bar->setContentsMargins(0,0,0,2);bar->setSpacing(1);bar->addStretch();
  auto button=[&](QString label,auto fn){
   auto p=new QPushButton(label);bar->addWidget(p);connect(p,&QPushButton::clicked,this,fn);return p;
  };
  connect(browse,&QPushButton::clicked,this,[this]{open(QFileDialog::getOpenFileName(this,"Open video",directory("movie"),"Video (*.mkv *.mp4 *.mov *.m4v *.avi)"));});
  loop.setCheckable(true);loop.setFixedSize(34,26);loop.setIconSize(QSize(19,19));
  loop.setProperty("compact",true);bar->addWidget(&loop);drawRepeat();bar->addSpacing(5);
  auto edge=[&](QString label,int action){
   auto b=button(label,[this,action]{edit(action);});
   b->setProperty("compact",true);b->setProperty("edge",true);b->setFixedSize(23,26);
   b->setToolTip(action?"Set Out [O]":"Set In [I]");
  };
  edge("I",0);
  auto keyButton=[&](QString label,Glyph glyph,auto fn){
   auto b=viewerButton(label,glyph);bar->addWidget(b);
   connect(b,&QPushButton::clicked,this,fn);return b;
  };
  keyButton("Back to In",Glyph::First,[this]{seek(start);});
  keyButton("Previous shot",Glyph::PrevShot,[this]{adjacentShot(-1);});
  keyButton("Previous frame [Left]",Glyph::Previous,[this]{if(!file.isEmpty())step(-1);});
  auto rewind=keyButton("Reverse [J]",Glyph::Reverse,[this]{if(!file.isEmpty())jog(-1);});
  auto counter=new QLabel("0");counter->setObjectName("frameReadout");counter->setAlignment(Qt::AlignCenter);
  counter->setFixedSize(76,26);counter->setToolTip("Frame from movie start • zero-based, estimated at the average frame rate");
  bar->addWidget(counter);
  connect(&timeline,&QSlider::valueChanged,this,[this,counter](int ms){counter->setText(QString::number(qMax<qint64>(0,qRound64((ms-originMs)*fps/1000.))));});
  auto play=keyButton("Play / Pause [Space]",Glyph::Play,[this]{toggle();});play->setObjectName("playToggle");
  keyButton("Next frame [Right]",Glyph::Next,[this]{if(!file.isEmpty())step(1);});
  keyButton("Next shot",Glyph::NextShot,[this]{adjacentShot(1);});
  keyButton("End of sequence",Glyph::Last,[this]{if(!file.isEmpty())seek(qMax(start,end-qRound(1000/fps)));});
  edge("O",1);bar->addSpacing(5);
  auto refreshButtons=[this,play,rewind]{
   auto indicate=[](QPushButton* b,Glyph glyph,bool active){
    if(b->property("playing").toBool()==active)return;
    b->setProperty("playing",active);b->setIcon(viewerGlyph(glyph,active));
    b->style()->unpolish(b);b->style()->polish(b);b->update();
   };
   indicate(rewind,Glyph::Reverse,reverse.isActive());
   bool running=player.isPlaying()||reverse.isActive();
   indicate(play,running?Glyph::Pause:Glyph::Play,running);
   play->setToolTip(running?"Pause [Space]":"Play [Space]");
   play->setAccessibleName(running?"Pause":"Play");
  };
  connect(&player,&QMediaPlayer::playbackStateChanged,this,refreshButtons);
  connect(&reverse,&QTimer::timeout,this,refreshButtons);
  refreshTransport=refreshButtons;
  connect(&loop,&QPushButton::clicked,this,[this]{cycleRepeat();});
  loop.setContextMenuPolicy(Qt::CustomContextMenu);
  connect(&loop,&QWidget::customContextMenuRequested,this,[this](QPoint pt){
   QMenu menu(this);
   menu.addAction("Loop sequence",[this]{setRepeat(Sequence);});
   menu.addAction("Loop shot",[this]{setRepeat(Shot);});
   menu.addAction("Off   Shift+R",[this]{setRepeat(Off);});
   menu.exec(loop.mapToGlobal(pt));
  });
  review.setTimerType(Qt::PreciseTimer);review.setInterval(10);
  connect(&review,&QTimer::timeout,this,[this]{advanceReview();});
  bar->addStretch();
  bar=new QHBoxLayout;rows->addLayout(bar);bar->setSpacing(2);
  info.setStyleSheet("background:#242424;border:1px solid #1d1d1d;padding:4px 8px;font:9pt Consolas;color:#ddd");info.setText("00:00:00.000");bar->addWidget(&info);bar->addSpacing(6);
  speed=new QComboBox;speed->addItems({"1×","0.5×","0.25×"});bar->addWidget(speed);
  connect(speed,&QComboBox::currentIndexChanged,this,[this](int i){player.setPlaybackRate(i==0?1.:i==1?.5:.25);});
  auto mute=new QPushButton("Mute");mute->setObjectName("mute");mute->setCheckable(true);bar->addWidget(mute);
  connect(mute,&QPushButton::toggled,&speaker,&QAudioOutput::setMuted);
  connect(&speaker,&QAudioOutput::mutedChanged,mute,&QPushButton::setChecked);
  mute->setToolTip("Mute preview only");
  bar->addStretch();
  QStringList labels={"In [I]","Out [O]","Split [S]","Merge","Move cut"};
  for(int i=2;i<5;i++)button(labels[i],[=]{edit(i);});
  bar->addSpacing(6);button("Name Sequence",[this]{nameSequence();});
  button("Fit to Sequence",[this]{fitSequence();})->setToolTip("Fit In to Out • Shift + F");
  bar->addStretch();

  auto stripTool=[&](QString name,bool gridIcon,auto fn){
   auto b=button("",fn);b->setFixedSize(32,26);b->setIconSize({18,18});
   b->setProperty("compact",true);b->setAccessibleName(name);b->setToolTip(name);
   b->setIcon(stripIcon(gridIcon));return b;
  };
  stripTool("Marks • Jump to an annotated frame",false,[this]{
   if(view.notes.isEmpty()){status.setText("Use M to annotate a paused frame");return;}
   QList<int> frames;for(auto key:view.notes.keys())frames<<key.toInt();
   std::sort(frames.begin(),frames.end());QMenu menu(this);
   for(int t:frames)menu.addAction(clockText(t))->setData(t);
   if(auto pick=menu.exec(QCursor::pos())){view.visibleMarks=true;seek(pick->data().toInt());}
  });
  auto grid=stripTool("Grid",true,[this]{setGrid(!shots.isWrapping());});grid->setCheckable(true);
  grid->setToolTip("Grid • Switch between a single strip and multiple rows");
  bar=new QHBoxLayout;rows->addLayout(bar);
  auto amount=new QLabel("Sensitivity 75%");amount->setMinimumWidth(104);bar->addWidget(amount);
  sensitivity.setRange(1,99);sensitivity.setValue(75);
  connect(&sensitivity,&QSlider::valueChanged,this,[=](int n){amount->setText(QString("Sensitivity %1%").arg(n));});
  sensitivity.setMaximumWidth(240);bar->addWidget(&sensitivity,1);
  button("Detect shots",[this]{detect();})->setObjectName("primary");
  bar->addStretch();
  summary=new QLabel;summary->setStyleSheet("color:#aab2ba;padding:0 6px");bar->addWidget(summary);
  button("Export settings…",[this]{showOptions();});
  auto exportMain=new QPushButton("Export MP4");exportMain->setObjectName("primary");bar->addWidget(exportMain);exportMenu(exportMain,false);
  buildOptions();
  root->addWidget(&controls);
  shots.setContextMenuPolicy(Qt::CustomContextMenu);
  connect(&shots,&QWidget::customContextMenuRequested,this,[this](QPoint pt){
   auto item=shots.itemAt(pt);if(!item)return;
   if(!item->isSelected())shots.setCurrentItem(item,QItemSelectionModel::ClearAndSelect);
   QMenu menu(this);
   menu.addAction("Merge",[this]{edit(3);});
   menu.addAction("Split at playhead",[this]{edit(2);});
   menu.addAction("Loop selection",[this]{stopReverse();cancelReview();startReview();});
   menu.addSeparator();
   menu.addAction("Add to Sequences",[this]{
    showRefs->setChecked(true);
    for(int i=0;i<shots.count();i++)if(shots.item(i)->isSelected())
     appendRef(QString("Shot %1").arg(i+1,4,10,QChar('0')),cuts[i],cuts[i+1],{});
    refs.scrollToBottom();persist();
   });
   menu.exec(shots.viewport()->mapToGlobal(pt));
  });
  shots.setSelectionMode(QAbstractItemView::ExtendedSelection);shots.setToolTip("Drag to Sequences • Ctrl + click to pick shots • Shift for a range • R to loop");shots.setViewMode(QListView::IconMode);shots.setWrapping(false);shots.setMovement(QListView::Static);
  shots.setItemDelegate(new ShotDelegate(&shots));shots.setMouseTracking(true);
  shots.setFlow(QListView::LeftToRight);shots.setIconSize({144,82});shots.setGridSize({164,112});shots.setFixedHeight(136);
  root->addWidget(&shots);shots.hide();
  auto footer=new QHBoxLayout;root->addLayout(footer);footer->setContentsMargins(0,0,0,2);
  status.setStyleSheet("background:#272727;color:#bfc5ca;border-top:1px solid #191919;padding:4px 9px;font:9pt Consolas");
  footer->addWidget(&status,1);
  progress.setRange(0,100);progress.setTextVisible(false);progress.setFixedHeight(8);progress.setMinimumWidth(180);
  percent.setMinimumWidth(44);percent.setAlignment(Qt::AlignCenter);
  footer->addWidget(&progress,2);footer->addWidget(&percent);footer->addWidget(&stop);progress.hide();percent.hide();
  stop.hide();status.setMinimumWidth(0);status.setSizePolicy(QSizePolicy::Ignored,QSizePolicy::Preferred);status.setText("Drop an MKV, MP4 or MOV here");
  connect(&stop,&QPushButton::clicked,this,[this]{busy=false;proc.kill();proc.waitForFinished(1500);if(!tmp.isEmpty())QFile::remove(tmp);finish("Stopped");});
  view.setAcceptDrops(true);view.setFocusPolicy(Qt::ClickFocus);
  qApp->installEventFilter(this);
  connect(&reverse,&QTimer::timeout,this,[this]{
   int pos=qMax(start,base+int(elapsed.elapsed()*shuttle));
   timeline.setValue(pos);timeline.follow(pos);player.setPosition(pos);
   if(pos<=start)stopReverse();
  });
  connect(&shots,&QListWidget::itemDoubleClicked,this,[this](QListWidgetItem* item){
   stopReverse();cancelReview();
   shots.setCurrentItem(item,QItemSelectionModel::ClearAndSelect);
   startReview();shots.setFocus();arrowList=&shots;
  });

  connect(&shots,&QListWidget::itemClicked,this,[this](QListWidgetItem* item){arrowList=&shots;if(QApplication::keyboardModifiers()&(Qt::ShiftModifier|Qt::ControlModifier))return;cueShot(shots.row(item),player.isPlaying()||reverse.isActive());});
  connect(&timeline,&QSlider::sliderMoved,this,[this](int v){seek(v);});
  connect(&player,&QMediaPlayer::positionChanged,this,[this](qint64 t){
   if(!timeline.isSliderDown()&&!reverse.isActive()){timeline.setValue(int(t));if(player.isPlaying())timeline.follow(int(t));}
   info.setText(clockText(int(t)));
  });
 }
 QComboBox *speed=nullptr;
 QTimer reverse;
 std::function<void()> refreshTransport;
 void stopReverse(){reverse.stop();if(refreshTransport)refreshTransport();}
 QElapsedTimer elapsed;
 int base=0,shuttle=0;
 void resetSpeed(){
  stopReverse();shuttle=0;player.setPlaybackRate(1.);
  speed->setCurrentIndex(0);
 }
 void toggle(){
  if(reverse.isActive()||player.isPlaying()){stopReverse();player.pause();shuttle=0;}
  else forward();
 }
 int shotAt(int t)const{
  return qBound(0,int(std::upper_bound(cuts.cbegin(),cuts.cend(),t)-cuts.cbegin())-1,qMax(0,int(cuts.size())-2));
 }
 void cueShot(int row,bool playNow){
  if(row<0||row+1>=cuts.size())return;
  shots.setCurrentRow(row,QItemSelectionModel::ClearAndSelect);
  shots.scrollToItem(shots.item(row),QAbstractItemView::EnsureVisible);
  stopReverse();cancelReview();
  int t=cuts[row];
  if(repeatMode==Selection){repeatMode=Shot;drawRepeat();}
  timeline.follow(t);timeline.setValue(t);
  if(repeatMode==Shot)ranges.append(qMakePair(t,cuts[row+1]));
  else ranges.append(qMakePair(start,end));
  once=repeatMode==Off;
  if(!playNow)player.pause();
  player.setPosition(t);
  if(playNow){review.start();player.play();}
 }
 void adjacentShot(int dir){
  if(file.isEmpty()||cuts.size()<2)return;
  bool playing=player.isPlaying()||reverse.isActive();
  if(!refRows.isEmpty()){
   int row=qBound(0,refRows.at(currentRange)+dir,refs.count()-1);
   refs.setCurrentRow(row,QItemSelectionModel::ClearAndSelect);
   if(playing)playRefs(false,repeatMode!=Off);
   else cueReference(row);
   return;
  }
  int row=shotAt(timeline.value())+dir;
  if(row>=0&&row<shots.count())cueShot(row,playing);
 }
 void cueReference(int row){
  if(row<0||row>=refs.count())return;
  auto r=refs.item(row)->data(Qt::UserRole).toJsonObject();
  int t=r["in"].toInt();seek(t);
  ranges.append(qMakePair(t,r["out"].toInt()));refRows.append(row);once=repeatMode==Off;
 }
 bool arrowNavigation(QWidget* focus,int key){
  bool back=key==Qt::Key_Left||key==Qt::Key_Up;
  int dir=back?-1:1;
  if(!arrowList||!(focus==arrowList||arrowList->isAncestorOf(focus))||
     !arrowList->currentItem()||!arrowList->currentItem()->isSelected()){
   arrowList=nullptr;step(dir);return true;
  }
  bool sideList=arrowList==&refs;
  auto &list=*arrowList;
  int row=list.currentRow();
  if(!sideList&&shots.isWrapping()&&(key==Qt::Key_Up||key==Qt::Key_Down)&&row>=0){
   auto box=shots.visualItemRect(shots.item(row));
   auto target=shots.itemAt(box.center()+QPoint(0,dir*shots.gridSize().height()));
   if(target)row=shots.row(target);
   else row=qBound(0,row+dir*qMax(1,shots.viewport()->width()/shots.gridSize().width()),shots.count()-1);
  }else row=row<0?0:qBound(0,row+dir,list.count()-1);
  if(sideList){refs.setCurrentRow(row,QItemSelectionModel::ClearAndSelect);playRefs(false,repeatMode!=Off);}
  else cueShot(row,true);
  return true;
 }
 void step(int dir){
  resetSpeed();
  if(file.isEmpty())return;
  int target=nearestFrame(qRound(currentFrameMs()+dir*1000./fps));
  if(target>=end)target=nearestFrame(qRound(end-1000./fps));
  seek(qBound(start,target,qMax(start,end-1)));
 }
 void jog(int dir){
  int rate=dir*shuttle>0?qMin(4,std::abs(shuttle)*2):1;
  resetSpeed();shuttle=dir*rate;
  if(dir<0){
   cancelReview();player.pause();base=timeline.value();if(base<=start||base>end)base=end;elapsed.start();reverse.start(40);refreshTransport();
  }else{
   player.setPlaybackRate(rate);forward();
  }
 }
 bool eventFilter(QObject* obj,QEvent* event)override{
  auto w=qobject_cast<QWidget*>(obj);
  if(!w||w->window()!=this||busy)return false;
  auto type=event->type();
  if(type==QEvent::MouseButtonPress||type==QEvent::WindowDeactivate||
     (type==QEvent::FocusOut&&obj==arrowList))arrowList=nullptr;
  if(obj==&timeline&&type==QEvent::MouseButtonPress&&static_cast<QMouseEvent*>(event)->modifiers().testFlag(Qt::ControlModifier)){
   player.pause();stopReverse();
  }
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
  if(k->key()==Qt::Key_Left||k->key()==Qt::Key_Right||k->key()==Qt::Key_Up||k->key()==Qt::Key_Down){
   if(k->modifiers().testFlag(Qt::ShiftModifier))return false;
   if(arrowNavigation(w,k->key()))return true;
  }
  switch(k->key()){
   case Qt::Key_I:edit(0);break;
   case Qt::Key_O:edit(1);break;
   case Qt::Key_Space:if(!k->isAutoRepeat())toggle();break;
   case Qt::Key_J:if(!k->isAutoRepeat())jog(-1);break;
   case Qt::Key_K:resetSpeed();player.pause();break;
   case Qt::Key_L:if(!k->isAutoRepeat())jog(1);break;
   case Qt::Key_R:if(!k->isAutoRepeat()){if(k->modifiers().testFlag(Qt::ShiftModifier))setRepeat(Off);else cycleRepeat();}break;
   case Qt::Key_F:if(k->modifiers().testFlag(Qt::ShiftModifier))fitSequence();else timeline.fit();break;
   case Qt::Key_S:if(!k->isAutoRepeat())edit(2);break;
   case Qt::Key_M:if(!k->isAutoRepeat()){
    if(k->modifiers().testFlag(Qt::ShiftModifier)){view.visibleMarks=!view.visibleMarks;view.update();}
    else frameReview();
   }break;
   case Qt::Key_BracketLeft:case Qt::Key_Comma:step(-1);break;
   case Qt::Key_BracketRight:case Qt::Key_Period:case Qt::Key_Semicolon:step(1);break;
   default:return false;
  }
  return true;
 }
};
int main(int argc,char** argv){
 qputenv("QT_MEDIA_BACKEND","ffmpeg");
 QApplication app(argc,argv);
 const QPixmap logo(":/assets/icon256.png");
 QIcon icon;
 for(int size:{16,20,24,32,40,48,64,96,128,256})
  icon.addPixmap(logo.scaled(size,size,Qt::KeepAspectRatio,Qt::SmoothTransformation));
 app.setWindowIcon(icon);
 Window window;window.show();
 if(argc==3&&app.arguments().at(1)=="--smoke"){
  if(logo.isNull()||app.windowIcon().isNull()||window.windowIcon().pixmap(16).isNull()||
     !window.windowHandle()||window.windowHandle()->icon().pixmap(32).isNull())return 10;
  QStandardPaths::setTestModeEnabled(true);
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
     auto play=window.findChild<QPushButton*>("playToggle");
     if(!play){app.exit(35);return;}
     window.cueShot(0,false);window.adjacentShot(1);
     if(window.shots.currentRow()!=1||window.player.isPlaying()){app.exit(36);return;}
     play->click();window.shots.itemClicked(window.shots.item(2));
     if(!window.player.isPlaying()||window.shots.currentRow()!=2){app.exit(37);return;}
     play->click();window.adjacentShot(-1);
     if(window.player.isPlaying()||window.shots.currentRow()!=1){app.exit(38);return;}
     window.shots.selectAll();
     window.shots.itemDoubleClicked(window.shots.item(1));
     if(!window.loop.isChecked()||window.ranges.size()!=1||window.ranges.first()!=qMakePair(1000,2000)){app.exit(5);return;}
     if(qEnvironmentVariableIsSet("SFC_TOOLBAR_CAPTURE")){
      window.layout()->activate();
      int y=window.timeline.mapTo(&window,QPoint()).y();
      int h=window.controls.geometry().bottom()-y+2;
      if(h<80||!window.grab(QRect(0,y,window.width(),h)).save("controls.png")){app.exit(34);return;}
     }
     window.timeline.down=window.timeline.width()/2;
     window.timeline.anchor=window.timeline.at(window.timeline.down);
     window.timeline.zoom(500);
     if(window.timeline.span!=500||std::abs(window.timeline.at(window.timeline.down)-window.timeline.anchor)>1){app.exit(6);return;}
     window.cancelReview();
     auto named=window.snapshot();named["name"]="Test sequence";
     window.sessions.append(named);window.selectGroup(1);
     window.appendRef("Middle",1000,2000,{});
     if(window.refs.item(0)->icon().isNull()&&window.shots.item(1)->icon().isNull())window.sidePreview();
     window.refs.setCurrentRow(0);window.playRefs(false,true);
     if(window.shots.count()!=3||window.ranges.size()!=1||window.ranges.first()!=qMakePair(1000,2000)){app.exit(7);return;}
     window.choose(0);window.choose(1);
     if(window.refs.count()!=1||window.shots.count()!=3||window.seq.text()!="Test sequence"){app.exit(8);return;}
     window.persist();
     if(!window.restore(window.cacheFile())||window.refs.count()!=1||window.shots.count()!=3){app.exit(9);return;}
     window.cancelReview();
     window.setRepeat(Window::Off);window.refs.setCurrentRow(0);window.refs.itemClicked(window.refs.item(0));
     if(!window.once||window.refRows.size()!=1||window.loop.isChecked()){app.exit(11);return;}
     window.player.pause();auto pausedAt=window.player.position();
     window.loop.click();if(window.repeatMode!=Window::Sequence||window.player.isPlaying()||window.player.position()!=pausedAt){app.exit(12);return;}
     window.loop.click();if(window.repeatMode!=Window::Shot||window.player.isPlaying()||window.player.position()!=pausedAt){app.exit(13);return;}
     window.setRepeat(Window::Off);
     window.cancelReview();window.player.pause();
     auto mute=window.findChild<QPushButton*>("mute");if(!mute){app.exit(14);return;}
     mute->click();if(!window.speaker.isMuted()||!mute->isChecked()){app.exit(15);return;}
     window.setGrid(true);window.shots.selectAll();window.edit(3);
     if(window.shots.count()!=1||!window.shots.isWrapping()){app.exit(16);return;}
     window.seek(1000);window.edit(2);
     if(window.shots.count()!=2||window.cuts.at(1)!=1000){app.exit(17);return;}
     auto pos=window.timeline.value();
     QWheelEvent wheel(QPointF(10,10),QPointF(10,10),{},QPoint(0,120),Qt::NoButton,Qt::NoModifier,Qt::NoScrollPhase,false);
     QApplication::sendEvent(&window.view,&wheel);
     if(window.timeline.value()!=pos){app.exit(21);return;}
     window.arrowNavigation(&window.shots,Qt::Key_Right);
     if(window.timeline.value()<=pos||window.player.isPlaying()){app.exit(39);return;}
     window.shots.itemClicked(window.shots.item(0));
     window.arrowNavigation(&window.shots,Qt::Key_Right);
     if(window.shots.currentRow()!=1||!window.player.isPlaying()){app.exit(40);return;}
     window.player.pause();window.seek(pos);
     if(window.visibleFrame().isNull()){app.exit(22);return;}
     window.start=300;window.end=2100;window.fitSequence();
     if(window.timeline.left!=300||window.timeline.span!=1800){app.exit(18);return;}
     FrameReview editor(&window,window.view.image,{},"test");
     editor.canvas.marks.append(QJsonObject{{"k","A"},{"p",QJsonArray{QJsonArray{20,30},QJsonArray{160,180}}},{"w",3},{"c","#ffcc00"}});
     if(editor.canvas.flattened().isNull()){app.exit(19);return;}
     window.view.notes["1000"]=editor.canvas.marks;
     if(!window.persist()||!window.restore(window.cacheFile())||!window.view.notes.contains("1000")){app.exit(20);return;}
     timer->stop();
     window.shots.setCurrentRow(1,QItemSelectionModel::ClearAndSelect);
     window.plan(false,Window::SelectedFiles);
     if(window.jobs.size()!=1||window.refNumbers.first()!=2){app.exit(23);return;}
     window.plan(false,Window::AllFiles);
     if(window.jobs.size()!=window.shots.count()){app.exit(24);return;}
     window.appendRef("First",0,500,{});
     window.refs.setCurrentRow(1,QItemSelectionModel::ClearAndSelect);
     window.plan(true,Window::SelectedFiles);
     if(window.jobs.size()!=1||window.jobs.first().first!=0){app.exit(25);return;}
     window.plan(true,Window::OneVideo);
     if(window.jobs.size()!=2||window.jobs.first().first!=1000||window.jobs.last().first!=0){app.exit(26);return;}
     window.gpu.setChecked(false);window.audio.setChecked(true);
     auto out=window.file+".edit.mp4";
     if(window.sourceW!=640||window.sourceH!=360||window.view.formatLabel.isEmpty()){app.exit(28);return;}
     auto movieDir=window.directory("movie");
     window.remember("export",QDir::tempPath());
     if(window.directory("export")!=QDir::tempPath()||window.directory("movie")!=movieDir){app.exit(29);return;}
     auto old=window.view.image;
     QImage bars(1920,1080,QImage::Format_RGB32);bars.fill(Qt::black);
     {QPainter paint(&bars);paint.fillRect(0,111,1920,858,Qt::white);}
     window.sourceW=1920;window.sourceH=1080;window.view.image=bars;
     window.sizeMode.setCurrentIndex(3);
     if(window.border.value()!=111||window.layoutForExport().canvas!=QSize(1920,858)){app.exit(30);return;}
     window.sizeMode.setCurrentIndex(7);
     if(window.layoutForExport().canvas!=QSize(3840,1716)){app.exit(31);return;}
     window.sizeMode.setCurrentIndex(4);
     if(window.layoutForExport().canvas!=QSize(1080,1920)){app.exit(32);return;}
     window.sizeMode.setCurrentIndex(8);
     if(window.layoutForExport().canvas!=QSize(2160,3840)){app.exit(33);return;}
     window.sourceW=640;window.sourceH=360;window.view.image=old;
     window.border.setValue(0);window.sizeMode.setCurrentIndex(0);
     window.beginEdit(out);
     auto check=new QTimer(&window);
     QObject::connect(check,&QTimer::timeout,&window,[&,out]{
      if(window.busy)return;
      if(!QFileInfo::exists(out)||window.progress.value()!=100){
       QFile err(QCoreApplication::applicationDirPath()+"/smoke.log");if(err.open(QIODevice::WriteOnly))err.write(window.status.text().toUtf8());
       app.exit(27);return;
      }
      app.exit(0);
     });
     check->start(100);
    }
   }
  });
  timer->start(120);
  QTimer::singleShot(26000,&window,[&]{
   QFile log(QCoreApplication::applicationDirPath()+"/smoke.log");
   if(log.open(QIODevice::WriteOnly))log.write((window.view.message+" "+window.status.text()+" "+window.player.errorString()+" frames "+QString::number(window.view.rendered)).toUtf8());
   app.exit(2);
  });
 }else if(argc>1)window.open(app.arguments().at(1));
 return app.exec();
}