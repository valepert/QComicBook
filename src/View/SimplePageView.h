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

#ifndef __SIMPLEPAGEVIEW_H
#define __SIMPLEPAGEVIEW_H

#include <QList>
#include "Page.h"
#include "PageViewBase.h"

class QVBoxLayout;

namespace QComicBook {
class ComicPageImage;

class SimplePageView : public PageViewBase
{
    Q_OBJECT

protected:
    void recreateComicPageImage();
    void resizeEvent(QResizeEvent *e) override;
    void wheelEvent(QWheelEvent *e) override;
    void scrollContentsBy(int dx, int dy) override;

protected slots:
    void propsChanged() override;
    void jobCompleted(const QComicBook::ImageJobResult &result) override;

public slots:
    void setImage(const QComicBook::Page &img1) override;
    void setImage(const QComicBook::Page &img1, const QComicBook::Page &img2) override;
    void gotoPage(int n) override;
    void scrollToTop() override;
    void scrollToBottom() override;
    void clear() override;

public:
    SimplePageView(QWidget *parent, int physicalPages, const ViewProperties &props);
    ~SimplePageView() override;

    int visiblePages() const override;
    int viewWidth() const override;
    void setNumOfPages(int n) override;
    int currentPage() const override;

private:
    int wheelupcnt, wheeldowncnt;
    static const int EXTRA_WHEEL_SPIN; //number of extra wheel spins to flip the page
    static const float
            JUMP_FACTOR; //factor used to calculate the amount of space to scroll when scrolling page with space
    ComicPageImage *imgLabel;
    int m_currentPage;
};
} // namespace QComicBook

#endif
