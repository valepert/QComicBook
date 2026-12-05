/*
 * This file is a part of QComicBook.
 *
 * Copyright (C) 2005-2009 Pawel Stolowski <stolowski@gmail.com>
 *
 * QComicBook is free software; you can redestribute it and/or modify it
 * under terms of GNU General Public License by Free Software Foundation.
 *
 * This program is distributed in the hope that it will be useful, but
 * WITHOUT ANY WARRANTY. See GPL for more details.
 */

#ifndef __PAGEVIEWBASE_H
#define __PAGEVIEWBASE_H

#include <QGraphicsView>
#include "ViewProperties.h"
#include <ComicFrame.h>

class QMenu;
class QGraphicsScene;

namespace QComicBook {
class PageWidget;
class Page;
class Lens;
class ComicImage;
struct ImageJobResult;

enum Scaling { Smooth, Fast };

class PageViewBase : public QGraphicsView
{
    Q_OBJECT

signals:
    void currentPageChanged(int);
    void bottomReached();
    void topReached();
    void doubleClick();
    void requestPage(int);
    void requestTwoPages(int);
    void cancelPageRequest(int);
    void cancelTwoPagesRequest(int);
    void pageReady(const QComicBook::Page &);
    void twoPagesReady(const QComicBook::Page &, const QComicBook::Page &);

public slots:
    void showLens(bool f, double ratio);
    void setLensZoom(double ratio);
    virtual void setImage(const QComicBook::Page &img1) = 0;
    virtual void setImage(const QComicBook::Page &img1, const QComicBook::Page &img2) = 0;
    virtual void clear() = 0;
    virtual void gotoPage(int n) = 0;
    virtual void scrollToTop() = 0;
    virtual void scrollToBottom() = 0;
    virtual void jumpUp();
    virtual void jumpDown();
    virtual void nextFrame();
    virtual void prevFrame();

    virtual void setTwoPagesMode(bool f);
    virtual void setMangaMode(bool f);
    virtual void setBackground(const QColor &color);
    virtual void setSmallCursor(bool f);
    virtual void showPageNumbers(bool f);
    virtual void setRotation(QComicBook::Rotation r);
    virtual void rotateRight();
    virtual void rotateLeft();
    virtual void resetRotation();
    virtual void setSize(QComicBook::Size s);
    virtual void scrollUp();
    virtual void scrollDown();
    virtual void scrollUpFast();
    virtual void scrollDownFast();
    virtual void scrollRight();
    virtual void scrollLeft();
    virtual void scrollRightFast();
    virtual void scrollLeftFast();
    virtual void propsChanged() = 0;

protected slots:
    virtual void jobCompleted(const QComicBook::ImageJobResult &job) = 0;

public:
    PageViewBase(QWidget *parent, int physicalPages, const ViewProperties &props);
    ~PageViewBase() override;

    void enableScrollbars(bool f);
    QMenu *contextMenu() const;
    ViewProperties &properties();
    bool onBottom();
    bool onTop();

    virtual void setNumOfPages(int n);
    int numOfPages() const;
    virtual int visiblePages() const = 0;
    virtual int viewWidth() const = 0;
    virtual int currentPage() const = 0;
    virtual int nextPage(int page) const;
    virtual int previousPage(int page) const;
    virtual int roundPageNumber(int page) const;

protected:
    void resizeEvent(QResizeEvent *e) override;
    void contextMenuEvent(QContextMenuEvent *e) override;
    void mouseMoveEvent(QMouseEvent *e) override;
    void mousePressEvent(QMouseEvent *e) override;
    void mouseReleaseEvent(QMouseEvent *e) override;
    void mouseDoubleClickEvent(QMouseEvent *e) override;
    void center(ComicImage *w, bool horizontal = true, bool vertical = true);
    void scrollByDelta(int dx, int dy);
    void recalculateScrollSpeeds();
    void updateSceneRect();

    bool hasRequest(int page) const;
    void addRequest(int page, bool twoPages);
    void delRequest(int page, bool twoPages, bool cancel = true);
    void delRequests();

    ViewProperties props;
    QGraphicsScene *scene;

private:
    static const float
            JUMP_FACTOR; //factor used to calculate the amount of space to scroll when scrolling page with space
    QMenu *context_menu;
    int m_physicalPages;
    int lx, ly; //last mouse position when tracking mouse movements
    int spdx, spdy; //scroll speed
    int wheelupcnt, wheeldowncnt;
    QCursor *smallcursor;
    Lens *lens;
    QList<int> m_requestedPages;
};
} // namespace QComicBook

#endif
