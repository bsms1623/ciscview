#ifndef CLICKABLEGRAPHICSSCENE_H
#define CLICKABLEGRAPHICSSCENE_H

#include <QObject>
#include <QGraphicsSceneMouseEvent>
#include <QGraphicsScene>

class ClickableGraphicsScene : public QGraphicsScene
{
    Q_OBJECT
public:
    explicit ClickableGraphicsScene(QObject *parent = nullptr);

    void setID(int id);
    void setWidthHeight(int w, int h);
    int getID();

signals:
    void pixelClicked(int id, int x, int y);

protected:
    void mousePressEvent(QGraphicsSceneMouseEvent *event) override;
    void mouseMoveEvent(QGraphicsSceneMouseEvent *event) override;
    void mouseReleaseEvent(QGraphicsSceneMouseEvent *event) override;

private:
    void processEvent(const QPointF &point); // function for processing events

    bool isDragging=false;
    int itemID;
    int imageWidth;
    int imageHeight;
};

#endif // CLICKABLEGRAPHICSSCENE_H
