/*
 * This file is a part of QComicBook.
 *
 * Copyright (C) 2005-2011 Pawel Stolowski <stolowski@gmail.com>
 *
 * QComicBook is free software; you can redestribute it and/or modify it
 * under terms of GNU General Public License by Free Software Foundation.
 *
 * This program is distributed in the hope that it will be useful, but
 * WITHOUT ANY WARRANTY. See GPL for more details.
 */

#include "ImgPdfSink.h"
#include "../Page.h"
#include <QScreen>
#include <QFileInfo>
#include <QMutexLocker>

using namespace QComicBook;

ImgPdfSink::ImgPdfSink(int cacheSize) : ImgSink(cacheSize), pdfdoc(nullptr) { }

ImgPdfSink::~ImgPdfSink()
{
    delete pdfdoc;
}

int ImgPdfSink::open(const QString &path)
{
    emit progress(0, 1);
    pdfdoc = Poppler::Document::load(path).release();
    if (!pdfdoc || pdfdoc->isLocked()) {
        delete pdfdoc;
        pdfdoc = nullptr;
        return SINKERR_NOTFOUND;
    }

    pdfdoc->setRenderHint(Poppler::Document::Antialiasing, true);
    pdfdoc->setRenderHint(Poppler::Document::TextAntialiasing, true);

    QFileInfo info(path);
    setComicBookName(info.fileName(), path);

    emit progress(1, 1);
    return 0;
}

void ImgPdfSink::close()
{
    delete pdfdoc;
    pdfdoc = nullptr;
}

QImage ImgPdfSink::image(unsigned int num, int &result)
{
    result = 1;
    QMutexLocker lock(&docmtx);
    if (pdfdoc) {
        Poppler::Page *pdfpage = pdfdoc->page(num).release();
        if (pdfpage) {
            // render at physical resolution, so pages stay sharp on high-DPI (e.g. Retina) screens
            QImage img = pdfpage->renderToImage(dpiX * ratio, dpiY * ratio);
            img.setDevicePixelRatio(ratio);
            delete pdfpage;
            result = 0;
            return img;
        }
    }
    return QImage();
}

bool ImgPdfSink::setRenderScreen(const QScreen *screen)
{
    if (!screen)
        return false;
    QMutexLocker lock(&docmtx);
    const qreal x = screen->logicalDotsPerInchX(), y = screen->logicalDotsPerInchY();
    const qreal r = screen->devicePixelRatio();
    if (x == dpiX && y == dpiY && r == ratio)
        return false;
    dpiX = x;
    dpiY = y;
    ratio = r;
    clearCache(); // pages rendered for the previous screen
    return true;
}

int ImgPdfSink::numOfImages() const
{
    QMutexLocker lock(&docmtx);
    const int n = pdfdoc ? pdfdoc->numPages() : -1;
    return n;
}
