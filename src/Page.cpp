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

#include "Page.h"

using namespace QComicBook;

Page::Page() : m_number(-1), m_ratio(1.0) { }

Page::Page(int number, const QImage &image)
    : m_number(number), m_ratio(image.devicePixelRatio()), m_image(image)
{
    // the ratio is kept here: the image itself stays at 1, as the code that draws,
    // prints or scans it works in pixels
    m_image.setDevicePixelRatio(1.0);
}

QImage Page::getImage() const
{
    return m_image;
}

int Page::getNumber() const
{
    return m_number;
}

int Page::width() const
{
    return m_image.width();
}

int Page::height() const
{
    return m_image.height();
}

qreal Page::ratio() const
{
    return m_ratio;
}

QSize Page::logicalSize() const
{
    return QSize(qRound(m_image.width() / m_ratio), qRound(m_image.height() / m_ratio));
}
