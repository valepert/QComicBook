/*
 * This file is a part of QComicBook.
 *
 * Copyright (C) 2005-2012 Pawel Stolowski <stolowski@gmail.com>
 *
 * QComicBook is free software; you can redestribute it and/or modify it
 * under terms of GNU General Public License by Free Software Foundation.
 *
 * This program is distributed in the hope that it will be useful, but
 * WITHOUT ANY WARRANTY. See GPL for more details.
 */

#ifndef __CONTINUOUSPAGEVIEW_H
#define __CONTINUOUSPAGEVIEW_H

#include <QVector>
#include <QList>
#include <QVBoxLayout>
#include "CoordinateRangeList.h"
#include "Page.h"
#include "PageViewBase.h"

namespace QComicBook {
class ComicPageImage;

class ContinuousPageView : public PageViewBase
{
    Q_OBJECT

protected:
    void resizeEvent(QResizeEvent *e) override;
    void wheelEvent(QWheelEvent *e) override;
    void scrollContentsBy(int dx, int dy) override;

    void recreateComicPageImages();
    ComicPageImage *findComicPageImage(int pageNum) const;
    void recalculatePageSizes();
    QList<ComicPageImage *> findComicPageImagesInView() const;
    void disposeOrRequestPages();
    ComicPageImage *currentComicPageImage() const;

protected slots:
    void propsChanged() override;
    void jobCompleted(const QComicBook::ImageJobResult &result) override;

    void scrollbarRangeChanged(int min, int max);
    static bool isInView(int y1, int y2, int vy1, int vy2)
    {
        return std::min(y2, vy2) > std::max(y1, vy1);
    }

public slots:
    void setImage(const QComicBook::Page &img1) override;
    void setImage(const QComicBook::Page &img1, const QComicBook::Page &img2) override;
    void clear() override;
    void gotoPage(int n) override;
    void scrollToTop() override;
    void scrollToBottom() override;

public:
    ContinuousPageView(QWidget *parent, int physicalPages, const ViewProperties &props);
    ~ContinuousPageView() override;

    int visiblePages() const override;
    int viewWidth() const override;
    void setNumOfPages(int n) override;
    int currentPage() const override;

private:
    QVector<ComicPageImage *> imgLabel;
    CoordinateRangeList<int> m_ypos;
    int m_requestedPage; //page requested by call to gotoPage
    int m_firstVisible; //first visible page in the view
    double m_firstVisibleOffset; //visible portion (%) of first visible page

    friend class ContinuousPageViewDebug;
};
} // namespace QComicBook

#endif
