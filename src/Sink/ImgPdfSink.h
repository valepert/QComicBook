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

#ifndef __IMGPDFSINK_H
#define __IMGPDFSINK_H

#include "ImgSink.h"
#include <QStringList>
#include <QMutex>
#include <poppler-qt6.h>

namespace QComicBook {
class ImgPdfSink : public ImgSink
{
public:
    ImgPdfSink(int cacheSize = 0);
    ~ImgPdfSink() override;

    int open(const QString &path) override;
    void close() override;
    bool setRenderScreen(const QScreen *screen) override;
    QImage image(unsigned int num, int &result) override;
    int numOfImages() const override;
    QString getName(int /*maxlen*/ = 50) { return ""; }
    QString getFullName() const { return ""; }
    QString getFullFileName(int /*page*/) const override { return ""; }
    QStringList getDescription() const override { return QStringList(); }
    bool timestampDiffers(int /*page*/) const override { return false; }
    bool hasModifiedFiles() const override { return false; }
    bool supportsNext() const override { return false; }
    QString getNext() const override { return ""; }
    QString getPrevious() const override { return ""; }

private:
    Poppler::Document *pdfdoc;
    mutable QMutex docmtx; //!< mutex for pdf document and the rendering settings below
    qreal dpiX = 72, dpiY = 72; //!< logical resolution of the screen pages are rendered for
    qreal ratio = 1; //!< device pixel ratio of that screen
};
} // namespace QComicBook

#endif
