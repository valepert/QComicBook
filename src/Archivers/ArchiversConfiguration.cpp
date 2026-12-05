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

#include "ArchiversConfiguration.h"
#include "ArchiverStrategy.h"
#include "ZipArchiverStrategy.h"
#include "RarArchiverStrategy.h"
#include "AceArchiverStrategy.h"
#include "TargzArchiverStrategy.h"
#include "Tarbz2ArchiverStrategy.h"
#include "TarArchiverStrategy.h"
#include "P7zipArchiverStrategy.h"

using namespace QComicBook;

ArchiversConfiguration &ArchiversConfiguration::instance()
{
    static ArchiversConfiguration cfg;
    return cfg;
}

ArchiversConfiguration::ArchiversConfiguration()
{
    archivers.append(new ZipArchiverStrategy());
    archivers.append(new RarArchiverStrategy());
    archivers.append(new AceArchiverStrategy());
    archivers.append(new TargzArchiverStrategy());
    archivers.append(new Tarbz2ArchiverStrategy());
    archivers.append(new TarArchiverStrategy());
    archivers.append(new P7zipArchiverStrategy());

    for (ArchiverStrategy *s : std::as_const(archivers)) {
        s->configure();
    }
}

ArchiversConfiguration::~ArchiversConfiguration()
{
    for (ArchiverStrategy *s : std::as_const(archivers)) {
        delete s;
    }
}

ArchiverStrategy *ArchiversConfiguration::findStrategy(const QString &filename) const
{
    QFile file(filename);
    if (file.open(QIODevice::ReadOnly)) {
        for (ArchiverStrategy *s : archivers) {
            if (s->canOpen(&file)) {
                file.close();
                return s;
            }
        }
        file.close();
        for (ArchiverStrategy *s : archivers) {
            const QStringList exts = s->getExtensions();
            for (const QString &ext : exts) {
                if (filename.endsWith(ext, Qt::CaseInsensitive)) {
                    return s;
                }
            }
        }
    }
    return nullptr;
}

void ArchiversConfiguration::getExtractArguments(const QString &filename, QStringList &extract,
                                                 QStringList &list) const
{
    ArchiverStrategy *s = findStrategy(filename);
    if (s) {
        extract = s->getExtractArguments(filename);
        list = s->getListArguments(filename);
    } else {
        extract.clear();
        list.clear();
    }
}

QStringList ArchiversConfiguration::getExtractArguments(const QString &filename) const
{
    ArchiverStrategy *s = findStrategy(filename);
    if (s) {
        return s->getExtractArguments(filename);
    }
    return QStringList();
}

QStringList ArchiversConfiguration::getListArguments(const QString &filename) const
{
    ArchiverStrategy *s = findStrategy(filename);
    if (s) {
        return s->getListArguments(filename);
    }
    return QStringList();
}

QStringList ArchiversConfiguration::supportedOpenExtensions() const
{
    QStringList extlist;
    for (ArchiverStrategy *s : archivers) {
        const QStringList exts = s->getExtensions();
        for (const QString &ext : exts) {
            extlist.append("*" + ext);
        }
    }
    return extlist;
}

QList<ArchiverStatus> ArchiversConfiguration::getArchiversStatus() const
{
    QList<ArchiverStatus> status;
    for (ArchiverStrategy *s : archivers) {
        status.append(ArchiverStatus(*s));
    }
    return status;
}

QList<ArchiverHint> ArchiversConfiguration::getHints() const
{
    QList<ArchiverHint> hints;
    bool all_supported(true);
    for (ArchiverStrategy *s : archivers) {
        hints.append(s->getHints());
        all_supported = all_supported && s->isSupported();
    }
    if (!all_supported) {
        hints.append(ArchiverHint(tr("Some archives are not supported because essential external "
                                     "utilities are missing. "
                                     "Please install required executables and restart QComicBook. "
                                     "Note: if more than one executable is listed for given "
                                     "archive type, then it is sufficient to install "
                                     " just one of them."),
                                  ArchiverHint::Error));
    }
    return hints;
}
