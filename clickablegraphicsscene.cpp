#include "clickablegraphicsscene.h"

ClickableGraphicsScene::ClickableGraphicsScene(QObject *parent)
    : QGraphicsScene{parent}
{

    itemID=-1; //initialize with impossible index
    imageWidth=0;
    imageHeight=0;

    //setFlags(ItemIsSelectable); //needed to correctly note all mouse interactions
}

void ClickableGraphicsScene::setID(int id)
{
    itemID = id;
}

void ClickableGraphicsScene::setWidthHeight(int w, int h)
{
    imageWidth=w;
    imageHeight=h;
}

int ClickableGraphicsScene::getID()
{
    return itemID;
}

void ClickableGraphicsScene::processEvent(const QPointF &point) {
    // Calculate coordinates
    double iWidth = this->sceneRect().width();
    double iHeight = this->sceneRect().height();
    int xCoord = qFloor(static_cast<double>(this->imageWidth) * point.x() / iWidth);
    int yCoord = qFloor(static_cast<double>(this->imageHeight) * point.y() / iHeight);

    emit pixelClicked(itemID, xCoord, yCoord);
}

void ClickableGraphicsScene::mousePressEvent(QGraphicsSceneMouseEvent *event) {
    isDragging=true;
    processEvent(event->scenePos());
    QGraphicsScene::mousePressEvent(event);
}

void ClickableGraphicsScene::mouseMoveEvent(QGraphicsSceneMouseEvent *event) {
    if (isDragging==true) {
        processEvent(event->scenePos());
    }
    QGraphicsScene::mouseMoveEvent(event);
}

void ClickableGraphicsScene::mouseReleaseEvent(QGraphicsSceneMouseEvent *event) {
    isDragging = false;
    QGraphicsScene::mouseReleaseEvent(event);
}
