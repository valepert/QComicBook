/*
 * This file is a part of QComicBook.
 *
 * Copyright (C) 2005-2010 Pawel Stolowski <stolowski@gmail.com>
 *
 * QComicBook is free software; you can redestribute it and/or modify it
 * under terms of GNU General Public License by Free Software Foundation.
 *
 * This program is distributed in the hope that it will be useful, but
 * WITHOUT ANY WARRANTY. See GPL for more details.
 */

#ifndef __FRAME_VIEW_H
#define __FRAME_VIEW_H

#include "PageViewBase.h"
#include "Page.h"
#include <ComicFrameList.h>

class QVBoxLayout;
class QLabel;

namespace QComicBook {
class ComicFrameImage;

class FrameView : public PageViewBase
{
    Q_OBJECT

public:
    FrameView(QWidget *parent, int physicalPages, const ViewProperties &props);
    ~FrameView() override;

    void resizeEvent(QResizeEvent *e) override;
    int visiblePages() const override;
    int viewWidth() const override;
    int currentPage() const override;

public Q_SLOTS:
    void setImage(const QComicBook::Page &img1) override;
    void setImage(const QComicBook::Page &img1, const QComicBook::Page &img2) override;
    virtual void setFrames(const QComicBook::ComicFrameList &frames);
    void nextFrame() override;
    void prevFrame() override;
    void clear() override;
    void gotoPage(int n) override;
    void scrollToTop() override;
    void scrollToBottom() override;
    void propsChanged() override;
    void gotoFrame(int n);

Q_SIGNALS:
    //! a frame of page is shown; frameSize is in screen units, like Page::logicalSize()
    void frameShown(const QComicBook::Page &page, const QSize &frameSize);

protected Q_SLOTS:
    void jobCompleted(const QComicBook::ImageJobResult &result) override;

protected:
    int m_currentPage;
    int m_currentFrame;
    ComicFrameImage *m_frame;
    Page m_page;
    ComicFrameList m_frames;
    QVBoxLayout *m_layout;
};
} // namespace QComicBook

#endif
