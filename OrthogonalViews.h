#ifndef ORTHOGONALVIEWS_H
#define ORTHOGONALVIEWS_H

#include <QGraphicsScene>
#include <QGraphicsPixmapItem>
#include <QGraphicsLineItem>
#include <QGraphicsView>
#include <QDebug>
#include <QPixmap>
#include "clickablegraphicsscene.h"

// Define the Plane enum
enum Plane { X, Y, Z };

typedef QVector<QVector<QVector<double>>> RealVector3D;

// REGARDING THE CLICKABLE NAVIGATION THROUGH THE THREE PLANES:
// The signal-slot mechanism is not so simple here... the mainwindow function only interacts with
// "orthogonalviews" but it's the GraphicsScene that is responsible for the clicks. To get around
// this,  GraphicsScene emits a s ignal (ClickableGraphicsScene::pixelClicked) when  the mouse is
// pressed and  this is received by a slot in  the OrthogonalViews class (onPixelClicked()). Then
// this  slot  emits  it's own  signal (OrthogonalViews::pixelClicked) that  CAN be  received  by
// mainwindow.
//
// Doing it this way means that a regular QGraphicsView  can be used from mainwindow and from the
// QtDesigner. Implementing  ClickableGraphicsView  might seen simpler, but then you couldn't use
//  the QtDesigner to compose the UI without creating a new widget class...

//This is the class that is called by the MainWindow function.
class OrthogonalViews : public QObject //needs to inherit from QObject so it can work with signals/slots
{

    Q_OBJECT

public:
    OrthogonalViews(QObject* parent = nullptr);
    ~OrthogonalViews();

    void setViews(QGraphicsView *view1, QGraphicsView *view2, QGraphicsView *view3);
    void set3DArray(RealVector3D pixelData, const int nx, const int ny, const int nz);
    void setDisplayLimits(double min, double max); //the minimum display value
    void setPixelDims(double dx, double dy, double dz);
    void addLines(bool show);
    void showViews(int Xslice, int Yslice, int Zslice);

    //public members that can be accessed with myview.mymember;
    double displayMin, displayMax;
    int nx,ny,nz;
    double dx,dy,dz;
    bool showLines=false;

signals:
    void pixelClicked(int id, int x, int y);


private slots:
    void onPixelClicked(int id, int x, int y);

private:
    RealVector3D pixelData;
    int ***img8bit=nullptr;
    bool displayLimitSet=false, pixelsDimsSet=false;
    QGraphicsView *view1=nullptr, *view2=nullptr, *view3=nullptr;
    ClickableGraphicsScene *scene1=nullptr, *scene2=nullptr, *scene3=nullptr;
    QGraphicsPixmapItem *pixmapItem1, *pixmapItem2, *pixmapItem3;
    QGraphicsLineItem *rowLineX, *colLineX, *rowLineY, *colLineY, *rowLineZ, *colLineZ;
    int oldnx,oldny,oldnz; //keep the old dimensions because they might change between kspace and image and oversampling is used

    int*** create8bitArray();
    QPixmap generatePixmap(const Plane plane, const int slice);
    void setLines(Plane plane, ClickableGraphicsScene *scene, QPixmap *pixmap, int row, int col, QGraphicsLineItem *rowLine, QGraphicsLineItem *colLine);
};

#endif // ORTHOGONALVIEWS_H
