#pragma once
#include <QtWidgets>
#include <cmath>

// Review coordinates use a 1000-unit image width, independent of display DPI.
struct ReviewCanvas:QWidget{
 QImage frame;
 QJsonArray marks;
 QList<QJsonArray> undoStack,redoStack;
 QString tool="B"; QColor ink{"#ffca38"};
 int weight=4,selected=-1;
 bool dashed=false,drawing=false,panning=false,space=false;
 QPointF previous,offset;
 double zoom=1;
 QJsonArray before;
 QRectF target()const{
  QSizeF size=QSizeF(frame.size()).scaled(QSizeF(this->size()),Qt::KeepAspectRatio)*zoom;
  return QRectF(QPointF(width()/2.,height()/2.)-QPointF(size.width()/2,size.height()/2)+offset,size);
 }
 static QPointF point(QJsonValue v){auto a=v.toArray();return {a.at(0).toDouble(),a.at(1).toDouble()};}
 static QJsonArray xy(QPointF p){return {p.x(),p.y()};}
 static QPainterPath path(QJsonObject m){
  auto pts=m["p"].toArray();QPainterPath result;if(pts.isEmpty())return result;
  auto a=point(pts.first()),b=point(pts.last());QString k=m["k"].toString();
  auto box=QRectF(a,b).normalized();
  if(k=="R")result.addRect(box);
  else if(k=="O")result.addEllipse(box);
  else if(k=="T"||k=="N"){
   QFont font("Segoe UI");font.setBold(true);
   font.setPixelSize(14+m["w"].toInt()*2);
   QString label=m["text"].toString();
   if(k=="N"){result.addEllipse(a,17,17);a+=QPointF(24,7);}
   result.addText(a,font,label);
  }else{
   result.moveTo(a);
   for(int i=1;i<pts.size();i++){
    auto v=point(pts[i]);
    if(k=="S"&&i+1<pts.size())result.quadTo(v,(v+point(pts[i+1]))/2.);
    else result.lineTo(v);
   }
  }
  return result;
 }
 static void paintMarks(QPainter& p,const QRectF& rect,const QJsonArray& data,int sel=-1){
  p.save();p.setClipRect(rect);p.translate(rect.topLeft());p.scale(rect.width()/1000.,rect.width()/1000.);
  p.setRenderHint(QPainter::Antialiasing);
  for(int i=0;i<data.size();++i){
   auto m=data.at(i).toObject();QString k=m["k"].toString();auto pts=m["p"].toArray();if(pts.isEmpty())continue;
   auto a=point(pts.first()),b=point(pts.last());
   QColor c(m["c"].toString());int w=m["w"].toInt(4);
   QPen pen(c,w,m["dash"].toBool()?Qt::DashLine:Qt::SolidLine,Qt::RoundCap,Qt::RoundJoin);
   auto shape=path(m);p.setPen(pen);p.setBrush(Qt::NoBrush);
   if(k=="T"||k=="N"){
    p.fillPath(shape,c);
    if(k=="N"){
     QFont f("Segoe UI");f.setPixelSize(17);f.setBold(true);p.setFont(f);p.setPen(c.lightness()>135?Qt::black:Qt::white);
     p.drawText(QRectF(a.x()-17,a.y()-17,34,34),Qt::AlignCenter,QString::number(m["number"].toInt()));
    }
   }else p.drawPath(shape);
   if(k=="A"){
    QLineF line(b,a);line.setLength(qMin(line.length()*.45,12.+w*2));pen.setStyle(Qt::SolidLine);p.setPen(pen);
    line.setAngle(line.angle()+28);p.drawLine(line);line.setAngle(line.angle()-56);p.drawLine(line);
   }
   if(i==sel){p.setPen(QPen(QColor("#59d7ff"),1,Qt::DashLine));p.drawRect(shape.boundingRect().adjusted(-5,-5,5,5));}
  }
  p.restore();
 }
 QPointF local(QPointF v)const{auto r=target();return (v-r.topLeft())*(1000./r.width());}
 int hit(QPointF v){
  QPainterPathStroker stroke;stroke.setWidth(16);
  for(int i=int(marks.size())-1;i>=0;i--){auto shape=path(marks.at(i).toObject());if(stroke.createStroke(shape).contains(v)||shape.contains(v))return i;}
  return -1;
 }
 void commit(){
  if(before!=marks){undoStack.append(before);if(undoStack.size()>60)undoStack.removeFirst();redoStack.clear();}update();
 }
 void history(bool undo){
  auto &from=undo?undoStack:redoStack;auto &to=undo?redoStack:undoStack;
  if(from.isEmpty())return;to.append(marks);marks=from.takeLast();selected=-1;update();
 }
 void paintEvent(QPaintEvent*)override{
  QPainter p(this);p.fillRect(rect(),QColor("#101012"));p.setRenderHint(QPainter::SmoothPixmapTransform);
  p.drawImage(target(),frame);paintMarks(p,target(),marks,selected);
 }
 void wheelEvent(QWheelEvent* e)override{
  auto v=e->position(),mid=QPointF(width()/2.,height()/2.);double old=zoom;
  zoom=qBound(1.,zoom*std::exp2(e->angleDelta().y()/480.),16.);
  offset=zoom==1?QPointF():v-mid-(v-mid-offset)*(zoom/old);update();
 }
 void mousePressEvent(QMouseEvent* e)override{
  setFocus();previous=e->position();
  if(e->button()==Qt::MiddleButton||space||tool=="H"){panning=true;return;}
  if(e->button()!=Qt::LeftButton||!target().contains(previous))return;
  before=marks;auto v=local(previous);selected=-1;
  if(tool=="V"||tool=="X"){
   selected=hit(v);drawing=true;
   if(tool=="X"&&selected>=0){marks.removeAt(selected);selected=-1;}update();return;
  }
  QJsonObject m{{"k",tool},{"p",QJsonArray{xy(v),xy(v)}},{"c",ink.name()},{"w",weight},{"dash",dashed}};
  if(tool=="T"||tool=="N"){
   bool ok=false;auto label=QInputDialog::getText(this,"Review",tool=="T"?"Text":"Note",QLineEdit::Normal,{},&ok);
   if(!ok||(tool=="T"&&label.isEmpty()))return;
   int n=1;for(auto entry:marks)n=qMax(n,entry.toObject()["number"].toInt()+1);
   m["text"]=label;if(tool=="N")m["number"]=n;
   marks.append(m);commit();return;
  }
  marks.append(m);drawing=true;update();
 }
 void mouseMoveEvent(QMouseEvent* e)override{
  auto delta=e->position()-previous;previous=e->position();
  if(panning){offset+=delta;update();return;}
  if(!drawing)return;
  auto v=local(previous);
  if(tool=="X"){int i=hit(v);if(i>=0)marks.removeAt(i);update();return;}
  int i=tool=="V"?selected:int(marks.size())-1;if(i<0||i>=marks.size())return;
  auto m=marks.at(i).toObject();auto pts=m["p"].toArray();
  if(tool=="V"){for(int j=0;j<pts.size();j++)pts[j]=xy(point(pts.at(j))+delta*(1000./target().width()));}
  else if(tool=="B"||tool=="S")pts.append(xy(v));
  else pts[1]=xy(v);
  m["p"]=pts;marks[i]=m;update();
 }
 void mouseReleaseEvent(QMouseEvent*)override{panning=false;if(drawing){drawing=false;commit();}}
 QImage flattened()const{
  QImage out=frame.convertToFormat(QImage::Format_ARGB32_Premultiplied);QPainter p(&out);paintMarks(p,QRectF(out.rect()),marks);p.end();return out;
 }
};

struct FrameReview:QDialog{
 ReviewCanvas canvas;
 QMap<QString,QPushButton*> buttons;
 QCheckBox dash{"Dashed"};
 void selectTool(QString key){
  canvas.tool=key;canvas.selected=-1;canvas.update();canvas.setFocus();
  for(auto it=buttons.begin();it!=buttons.end();++it)it.value()->setChecked(it.key()==key);
 }
 FrameReview(QWidget *parent,QImage frame,QJsonArray saved,QString stamp):QDialog(parent){
  setWindowTitle("Frame Review   /   "+stamp);resize(parent->size());setMinimumSize(820,460);
  canvas.frame=frame;canvas.marks=saved;canvas.setFocusPolicy(Qt::StrongFocus);
  auto layout=new QVBoxLayout(this);auto tools=new QHBoxLayout;layout->addLayout(tools);tools->addStretch();
  for(QString desc:QStringList{"H Pan","V Select","B Pen","S Smooth","A Arrow","L Line","R Box","O Ellipse","T Text","N Note","X Erase"}){
   auto key=desc.left(1);auto b=new QPushButton(desc.mid(2));b->setCheckable(true);b->setAutoDefault(false);b->setToolTip(desc);
   buttons[key]=b;tools->addWidget(b);connect(b,&QPushButton::clicked,this,[this,key]{selectTool(key);});
  }
  tools->addStretch();layout->addWidget(&canvas,1);auto bar=new QHBoxLayout;layout->addLayout(bar);
  auto add=[&](QString label,auto fn){auto b=new QPushButton(label);b->setAutoDefault(false);bar->addWidget(b);connect(b,&QPushButton::clicked,this,fn);return b;};
  auto color=add("Color",[this]{auto c=QColorDialog::getColor(canvas.ink,this);if(c.isValid()){canvas.ink=c;static_cast<QPushButton*>(sender())->setStyleSheet("border-bottom:4px solid "+c.name());}});
  color->setStyleSheet("border-bottom:4px solid #ffca38");
  auto width=new QSpinBox;width->setRange(1,14);width->setValue(4);bar->addWidget(width);
  connect(width,&QSpinBox::valueChanged,this,[this](int w){canvas.weight=w;});
  bar->addWidget(&dash);connect(&dash,&QCheckBox::toggled,this,[this](bool v){canvas.dashed=v;});
  add("Undo",[this]{canvas.history(true);});add("Redo",[this]{canvas.history(false);});
  add("Clear",[this]{canvas.before=canvas.marks;canvas.marks={};canvas.selected=-1;canvas.commit();});
  bar->addStretch();
  add("Copy",[this]{QApplication::clipboard()->setImage(canvas.flattened());});
  add("Export PNG",[this,stamp]{
   auto path=QFileDialog::getSaveFileName(this,"Export frame","Review_"+QString(stamp).replace(':','-')+".png","PNG (*.png)");
   if(!path.isEmpty()&&!canvas.flattened().save(path))QMessageBox::warning(this,"Export","Cannot save PNG");
  });
  add("Done  [M]",[this]{accept();})->setObjectName("primary");selectTool("B");
 }
 void keyReleaseEvent(QKeyEvent* e)override{if(e->key()==Qt::Key_Space)canvas.space=false;else QDialog::keyReleaseEvent(e);}
 void keyPressEvent(QKeyEvent* e)override{
  QString key=QString(QChar(ushort(e->key())));
  if(e->matches(QKeySequence::Undo))canvas.history(true);
  else if(e->matches(QKeySequence::Redo))canvas.history(false);
  else if(e->matches(QKeySequence::Copy))QApplication::clipboard()->setImage(canvas.flattened());
  else if(e->key()==Qt::Key_M||e->key()==Qt::Key_Escape)accept();
  else if(e->key()==Qt::Key_Space)canvas.space=true;
  else if(e->key()==Qt::Key_Delete&&canvas.selected>=0&&canvas.selected<canvas.marks.size()){
   canvas.before=canvas.marks;canvas.marks.removeAt(canvas.selected);canvas.selected=-1;canvas.commit();
  }else if(buttons.contains(key)){selectTool(key);dash.setChecked(e->modifiers().testFlag(Qt::ShiftModifier));}
  else QDialog::keyPressEvent(e);
 }
};
