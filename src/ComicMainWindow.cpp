/*
 * This file is a part of QComicBook.
 *
 * Copyright (C) 2005-2009 Pawel Stolowski <pawel.stolowski@wp.pl>
 *
 * QComicBook is free software; you can redestribute it and/or modify it
 * under terms of GNU General Public License by Free Software Foundation.
 *
 * This program is distributed in the hope that it will be useful, but
 * WITHOUT ANY WARRANTY. See GPL for more details.
 */

#include "config.h"
#include "Bookmarks.h"
#include "ComicMainWindow.h"
#include "Page.h"
#include "ComicBookInfo.h"
#include "View/ContinuousPageView.h"
#include "View/SimplePageView.h"
#include "View/FrameView.h"
#include "Archivers/ArchiversConfiguration.h"
#include "Sink/ImgDirSink.h"
#include "Sink/ImgSinkFactory.h"
#include "AboutDialog.h"
#include "ComicBookSettings.h"
#include "History.h"
#include "ComicBookCfgDialog.h"
#include "StatusBar.h"
#include "ThumbnailsWindow.h"
#include "ThumbnailsView.h"
#include "ThumbnailLoaderThread.h"
#include "BookmarkManager.h"
#include "Utility.h"
#include "SystemInfoDialog.h"
#include "GoToPageWidget.h"
#include "PageLoaderThread.h"
#include "RecentFilesMenu.h"
#include "PrinterThread.h"
#include <FrameDetectThread.h>
#include "PrintProgressDialog.h"
#include "Job/ImageTransformThread.h"
#include "Debug/DebugController.h"
#include <QMenu>
#include <QStringList>
#include <QAction>
#include <QFileDialog>
#include <QFileInfo>
#include <QToolBar>
#include <QMessageBox>
#include <QMimeData>
#include <QLabel>
#include <QKeyEvent>
#include <QWidgetAction>
#include <QList>
#include <QUrl>
#include <QPrinter>
#include <QPrintDialog>
#include <QApplication>
#include <QScreen>
#include <QWindow>
#include "ComicBookDebug.h"

using namespace QComicBook;
using namespace Utility;

ComicMainWindow::ComicMainWindow(QWidget *parent)
    : QMainWindow(parent),
      currpage(0)
#ifdef DEBUG
      ,
      debugController(new DebugController(this))
#endif
{
    setupUi(this);
    // each desktop's own full-screen keys, e.g. Ctrl+Cmd+F on macOS, F11 on KDE
    actionFullscreen->setShortcuts(QKeySequence::FullScreen);
    updateCaption();
    setAttribute(Qt::WA_DeleteOnClose);

    cfg = &ComicBookSettings::instance();

    printer = QSharedPointer<QPrinter>(new QPrinter());

    pageLoader = new PageLoaderThread();
    frameDetect = new FrameDetectThread();

    //
    // Thumbnails window
    thumbswin = QPointer<ThumbnailsWindow>(new ThumbnailsWindow(this));
    thumbswin->setObjectName("ThumbnailsWindow");
    thumbswin->setAllowedAreas(Qt::AllDockWidgetAreas);
    addDockWidget(Qt::LeftDockWidgetArea, thumbswin);
    connect(thumbswin.data(), &ThumbnailsWindow::requestedPage, this, &ComicMainWindow::jumpToPage);
    connect(thumbswin.data(), &ThumbnailsWindow::shown, this,
            &ComicMainWindow::thumbnailsWindowShown);
    // queued, so that the main window has laid out the docks first
    connect(thumbswin.data(), &ThumbnailsWindow::shown, this, &ComicMainWindow::repairDockLayout,
            Qt::QueuedConnection);

    //
    // Actions
    QActionGroup *scaleActions = new QActionGroup(this);
    scaleActions->addAction(actionFitWidth);
    scaleActions->addAction(actionFitHeight);
    scaleActions->addAction(actionWholePage);
    scaleActions->addAction(actionOriginalSize);
    scaleActions->addAction(actionBestFit);
    connect(scaleActions, &QActionGroup::triggered, this, &ComicMainWindow::setPageSize);

    QActionGroup *viewTypeActions = new QActionGroup(this);
    viewTypeActions->addAction(actionContinuousView);
    viewTypeActions->addAction(actionSimpleView);
    viewTypeActions->addAction(actionFrameView);
    connect(viewTypeActions, &QActionGroup::triggered, this, &ComicMainWindow::changeViewType);

    actionExitFullScreen = new QAction(QString(), this);
    actionExitFullScreen->setShortcut(tr("Escape"));
    addAction(actionExitFullScreen);

    actionToggleThumbnails = thumbswin->toggleViewAction();
    actionToggleThumbnails->setIcon(QPixmap(":/icons/thumbnails.png"));
    actionToggleThumbnails->setShortcut(tr("Alt+t"));
    actionToggleThumbnails->setCheckable(true);
    toolBar->insertAction(actionShowInfo, actionToggleThumbnails);

    connect(actionOpenArchive, &QAction::triggered, this, &ComicMainWindow::browseArchive);
    connect(actionOpenDirectory, &QAction::triggered, this, &ComicMainWindow::browseDirectory);
    connect(actionOpenNext, &QAction::triggered, this, &ComicMainWindow::openNext);
    connect(actionOpenPrevious, &QAction::triggered, this, &ComicMainWindow::openPrevious);
    connect(actionPrint, &QAction::triggered, this, &ComicMainWindow::openPrintDialog);
    connect(actionSavePageAs, &QAction::triggered, this, &ComicMainWindow::savePageAs);
    connect(actionShowInfo, &QAction::triggered, this, &ComicMainWindow::showInfo);
    connect(actionExitFullScreen, &QAction::triggered, this, &ComicMainWindow::exitFullscreen);
    connect(actionNextPage, &QAction::triggered, this, &ComicMainWindow::nextPage);
    connect(actionForwardPage, &QAction::triggered, this, &ComicMainWindow::forwardPages);
    connect(actionFirstPage, &QAction::triggered, this, &ComicMainWindow::firstPage);
    connect(actionLastPage, &QAction::triggered, this, &ComicMainWindow::lastPage);
    connect(actionBackwardPage, &QAction::triggered, this, &ComicMainWindow::backwardPages);
    connect(actionQuit, &QAction::triggered, this, &QWidget::close);
    connect(actionFullscreen, &QAction::triggered, this, &ComicMainWindow::toggleFullScreen);
    connect(actionPreviousPage, &QAction::triggered, this, &ComicMainWindow::prevPage);
    connect(actionMangaMode, &QAction::toggled, this, &ComicMainWindow::toggleJapaneseMode);
    connect(actionTwoPages, &QAction::toggled, this, &ComicMainWindow::toggleTwoPages);
    connect(actionNextFrame, &QAction::triggered, this, &ComicMainWindow::nextFrame);
    connect(actionPreviousFrame, &QAction::triggered, this, &ComicMainWindow::prevFrame);

    //
    // Statusbar
    statusbar = new StatusBar(this);
    setStatusBar(statusbar);
    connect(actionToggleStatusbar, &QAction::toggled, statusbar, &QWidget::setVisible);
    actionToggleStatusbar->setChecked(cfg->showStatusbar());
    statusbar->setShown(cfg->showStatusbar());

    //
    // Lens zoom levels
    zoomgrp = new QActionGroup(this);
    action200->setChecked(true);
    action200->setData(2.0f);
    action300->setData(3.0f);
    action400->setData(4.0f);
    action800->setData(8.0f);
    zoomgrp->setExclusive(true);
    zoomgrp->addAction(action200);
    zoomgrp->addAction(action300);
    zoomgrp->addAction(action400);
    zoomgrp->addAction(action800);
    connect(zoomgrp, &QActionGroup::triggered, this, &ComicMainWindow::setLensZoom);

    setupComicImageView();

    //
    // File menu
    menuRecentFiles = new RecentFilesMenu(tr("Recently opened"), this, 10);
    menuFile->insertMenu(actionOpenNext, menuRecentFiles);
    connect(menuRecentFiles, &RecentFilesMenu::selected, this, &ComicMainWindow::recentSelected);
    connect(menuRecentFiles, &RecentFilesMenu::cleanupRequest, menuRecentFiles,
            &RecentFilesMenu::removeAll);
    connect(actionClose, &QAction::triggered, this, &ComicMainWindow::closeSink);

    // View menu
    menuView->insertAction(actionFullscreen, actionToggleThumbnails);
    menuView->insertSeparator(actionFullscreen);

    //
    // Navigation menu
    connect(actionJumpToPage, &QAction::triggered, this, [this] { showJumpToPage(); });
    connect(actionContinuousView, &QAction::toggled, this, &ComicMainWindow::toggleContinousView);
    actionTwoPages->setChecked(cfg->twoPagesMode());
    actionMangaMode->setChecked(cfg->japaneseMode());
    actionContinuousView->setChecked(cfg->continuousScrolling());

    //
    // Bookmarks menu
    bookmarks = QSharedPointer<Bookmarks>(new Bookmarks(menuBookmarks));
    connect(actionSetBookmark, &QAction::triggered, this, &ComicMainWindow::setBookmark);
    connect(actionRemoveBookmark, &QAction::triggered, this, &ComicMainWindow::removeBookmark);
    connect(menuBookmarks, &QMenu::triggered, this, &ComicMainWindow::bookmarkSelected);
    connect(actionManageBookmarks, &QAction::triggered, this,
            &ComicMainWindow::openBookmarksManager);
    bookmarks->load();

    //
    // Settings menu
    connect(actionToggleScrollbars, &QAction::toggled, this, &ComicMainWindow::toggleScrollbars);
    actionToggleScrollbars->setChecked(cfg->scrollbarsVisible());
    connect(actionConfigure, &QAction::triggered, this, &ComicMainWindow::showConfigDialog);
    menuSettings->insertAction(actionToggleStatusbar, toolBar->toggleViewAction());

    //
    // Help menu
    connect(actionShowSystemInfo, &QAction::triggered, this, &ComicMainWindow::showSysInfo);
    connect(actionShowAbout, &QAction::triggered, this, &ComicMainWindow::showAbout);
    connect(actionAboutQt, &QAction::triggered, this, &ComicMainWindow::showAboutQt);

    //
    // Debug menu
    QComicBookDebug(QMenu *debugMenu = new QMenu(tr("Debug"), this);
                    QAction *actionDebugContinuousView = new QAction(tr("Continuous View"), this);

                    connect(actionDebugContinuousView, &QAction::triggered, debugController,
                            &DebugController::showDebugContinuousView);
                    debugMenu->addAction(actionDebugContinuousView);
                    menubar->insertMenu(menuHelp->menuAction(), debugMenu);

                    QAction *actionDebugMemory = new QAction(tr("Memory"), this);
                    connect(actionDebugMemory, &QAction::triggered, debugController,
                            &DebugController::showDebugMemory);
                    debugMenu->addAction(actionDebugMemory);

                    debugMenu->addSeparator();

                    QActionGroup *debugRefreshGroup = new QActionGroup(this);

                    QAction *actionDebugDisableRefresh =
                            new QAction(tr("Disable auto-refresh"), this);
                    actionDebugDisableRefresh->setCheckable(true);
                    actionDebugDisableRefresh->setChecked(true);
                    connect(actionDebugDisableRefresh, &QAction::triggered, debugController,
                            &DebugController::disableAutoRefresh);
                    debugMenu->addAction(actionDebugDisableRefresh);
                    debugRefreshGroup->addAction(actionDebugDisableRefresh);

                    QAction *actionDebugRefresh1s = new QAction(tr("Refresh every 1s."), this);
                    actionDebugRefresh1s->setCheckable(true);
                    connect(actionDebugRefresh1s, &QAction::triggered, debugController,
                            &DebugController::autoRefreshEvery1sec);
                    debugMenu->addAction(actionDebugRefresh1s);
                    debugRefreshGroup->addAction(actionDebugRefresh1s);

                    QAction *actionDebugRefresh5s = new QAction(tr("Refresh every 5s."), this);
                    actionDebugRefresh5s->setCheckable(true);
                    connect(actionDebugRefresh5s, &QAction::triggered, debugController,
                            &DebugController::autoRefreshEvery5sec);
                    debugMenu->addAction(actionDebugRefresh5s);
                    debugRefreshGroup->addAction(actionDebugRefresh5s);

                    QAction *actionDebugRefresh30s = new QAction(tr("Refresh every 30s."), this);
                    actionDebugRefresh30s->setCheckable(true);
                    connect(actionDebugRefresh30s, &QAction::triggered, debugController,
                            &DebugController::autoRefreshEvery30sec);
                    debugMenu->addAction(actionDebugRefresh30s);
                    debugRefreshGroup->addAction(actionDebugRefresh30s);

                    menubar->insertMenu(menuHelp->menuAction(), debugMenu););

    QAction *which = actionOriginalSize;
    switch (cfg->pageSize()) {
    case FitWidth:
        which = actionFitWidth;
        break;
    case FitHeight:
        which = actionFitHeight;
        break;
    case BestFit:
        which = actionBestFit;
        break;
    case WholePage:
        which = actionWholePage;
        break;
    case Original:
        which = actionOriginalSize;
        break;
    }
    which->setChecked(true);

    which = actionContinuousView;
    switch (cfg->viewType()) {
    case Simple:
        which = actionSimpleView;
        break;
    case Continuous:
        which = actionContinuousView;
        break;
    case Frame:
        which = actionFrameView;
        break;
    }
    which->setChecked(true);

    //
    // copy all menu actions; this is needed for fullscreen mode if menubar is hidden
    addActions(menuBar()->actions());
    addAction(actionScrollRight);
    addAction(actionScrollLeft);
    addAction(actionScrollRightFast);
    ;
    addAction(actionScrollLeftFast);
    addAction(actionScrollUp);
    addAction(actionScrollDown);
    addAction(actionScrollUpFast);
    addAction(actionScrollDownFast);
    addAction(actionJumpDown);
    addAction(actionJumpUp);

    lastdir = cfg->lastDir();
    menuRecentFiles->set(cfg->recentlyOpened());

    cfg->restoreDockLayout(this);
    cfg->restoreGeometry(this);

    if (isFullScreen()) {
        applyFullscreenSettings();
    }

    //connect(cfg, SIGNAL(displaySettingsChanged(const QString &)), this, SLOT(reconfigureDisplay())); ??
    enableComicBookActions(false);

    pageLoader->start();
    frameDetect->start();

    thumbnailLoader = new ThumbnailLoaderThread();
    connect(thumbnailLoader, &ThumbnailLoaderThread::thumbnailLoaded, thumbswin.data(),
            &ThumbnailsWindow::setThumbnail);
    thumbnailLoader->start();
}

ComicMainWindow::~ComicMainWindow()
{
    ImageTransformThread::get()->stop();

    if (cfg->cacheThumbnails()) {
        ImgDirSink::removeThumbnails(cfg->thumbnailsAge());
    }

    saveSettings();

    frameDetect->stop();
    pageLoader->stop();
    thumbnailLoader->stop();
    pageLoader->wait();
    thumbnailLoader->wait();

    printer.clear();
    delete pageLoader;
    delete thumbnailLoader;

    if (sink) {
        sink.clear();
    }
}

void ComicMainWindow::setupContextMenu()
{
    QMenu *cmenu = view->contextMenu();
    pageinfo = new QLabel(cmenu);
    pageinfo->setMargin(3);
    pageinfo->setAlignment(Qt::AlignHCenter);
    pageinfo->setFrameStyle(QFrame::Box | QFrame::Raised);
    QWidgetAction *actionPageInfo = new QWidgetAction(this);
    actionPageInfo->setDefaultWidget(pageinfo);

    cmenu->addAction(actionNextPage);
    cmenu->addAction(actionPreviousPage);
    cmenu->addSeparator();
    cmenu->addAction(actionFitWidth);
    cmenu->addAction(actionFitHeight);
    cmenu->addAction(actionWholePage);
    cmenu->addAction(actionOriginalSize);
    cmenu->addAction(actionBestFit);
    cmenu->addSeparator();
    cmenu->addAction(actionRotateRight);
    cmenu->addAction(actionRotateLeft);
    cmenu->addAction(actionNoRotation);
    cmenu->addSeparator();
    cmenu->addAction(actionTwoPages);
    cmenu->addAction(actionMangaMode);
    cmenu->addSeparator();
    cmenu->addAction(actionFullscreen);
    cmenu->addAction(actionPageInfo);
}

void ComicMainWindow::setupComicImageView()
{
    _DEBUG;
    const int n = (sink != nullptr ? sink->numOfImages() : 0);
    if (view) {
        _DEBUG << "disconnecting old view";
        view->disconnect();
        pageLoader->disconnect();
        viewStack->removeWidget(view);
        view->deleteLater();
    }

    const ViewProperties props;
    actionNextFrame->setDisabled(true);
    actionPreviousFrame->setDisabled(true);
    actionTwoPages->setDisabled(false);
    actionMangaMode->setDisabled(!cfg->twoPagesMode());
    switch (cfg->viewType()) {
    case Continuous:
        view = QPointer<PageViewBase>(new ContinuousPageView(this, n, props));
        QComicBookDebug(debugController->setView(dynamic_cast<ContinuousPageView *>(view.data())););
        frameDetect->clear();
        break;
    case Simple:
        view = QPointer<PageViewBase>(new SimplePageView(this, n, props));
        frameDetect->clear();
        break;
    case Frame: {
        FrameView *frameView = new FrameView(this, n, props);
        view = QPointer<PageViewBase>(frameView);
        actionNextFrame->setDisabled(false);
        actionPreviousFrame->setDisabled(false);
        actionTwoPages->setDisabled(true);
        actionMangaMode->setDisabled(false);
        //
        // connect frame processing thread
        connect(pageLoader, &PageLoaderThread::pageLoaded, frameDetect,
                &FrameDetectThread::process);
        connect(frameDetect, &FrameDetectThread::framesReady, frameView, &FrameView::setFrames);
        connect(frameView, &FrameView::frameShown, statusbar, &StatusBar::setFrameInfo);
    } break;
    default:
        break;
    }

    //
    // the central widget stays the same: replacing it after a dock layout
    // was restored leaves the new view without room next to the docks
    viewStack->addWidget(view);
    viewStack->setCurrentWidget(view);
    view->setFocus();

    reconfigureDisplay();

    connect(actionPageTop, &QAction::triggered, view.data(), &PageViewBase::scrollToTop);
    connect(actionPageBottom, &QAction::triggered, view.data(), &PageViewBase::scrollToBottom);
    connect(actionScrollRight, &QAction::triggered, view.data(), &PageViewBase::scrollRight);
    connect(actionScrollLeft, &QAction::triggered, view.data(), &PageViewBase::scrollLeft);
    connect(actionScrollRightFast, &QAction::triggered, view.data(),
            &PageViewBase::scrollRightFast);
    connect(actionScrollLeftFast, &QAction::triggered, view.data(), &PageViewBase::scrollLeftFast);
    connect(actionScrollUp, &QAction::triggered, view.data(), &PageViewBase::scrollUp);
    connect(actionScrollDown, &QAction::triggered, view.data(), &PageViewBase::scrollDown);
    connect(actionScrollUpFast, &QAction::triggered, view.data(), &PageViewBase::scrollUpFast);
    connect(actionScrollDownFast, &QAction::triggered, view.data(), &PageViewBase::scrollDownFast);
    connect(actionRotateRight, &QAction::triggered, view.data(), &PageViewBase::rotateRight);
    connect(actionRotateLeft, &QAction::triggered, view.data(), &PageViewBase::rotateLeft);
    connect(actionNoRotation, &QAction::triggered, view.data(), &PageViewBase::resetRotation);
    connect(actionJumpDown, &QAction::triggered, view.data(), &PageViewBase::jumpDown);
    connect(actionJumpUp, &QAction::triggered, view.data(), &PageViewBase::jumpUp);
    connect(actionLens, &QAction::triggered, this, &ComicMainWindow::showLens);

    connect(view.data(), &PageViewBase::bottomReached, this, &ComicMainWindow::nextPage);
    connect(view.data(), &PageViewBase::topReached, this, &ComicMainWindow::prevPageBottom);

    connect(view.data(), &PageViewBase::doubleClick, this, &ComicMainWindow::nextPage);
    view->enableScrollbars(cfg->scrollbarsVisible());

    connect(view.data(), &PageViewBase::currentPageChanged, this,
            &ComicMainWindow::currentPageChanged);
    connect(pageLoader, &PageLoaderThread::pageLoaded, view.data(),
            qOverload<const Page &>(&PageViewBase::setImage));
    connect(pageLoader, &PageLoaderThread::twoPagesLoaded, view.data(),
            qOverload<const Page &, const Page &>(&PageViewBase::setImage));
    connect(view.data(), &PageViewBase::pageReady, this,
            qOverload<const Page &>(&ComicMainWindow::pageLoaded));
    connect(view.data(), &PageViewBase::twoPagesReady, this,
            qOverload<const Page &, const Page &>(&ComicMainWindow::pageLoaded));
    connect(view.data(), &PageViewBase::requestPage, pageLoader,
            qOverload<int>(&LoaderThreadBase::request));
    connect(view.data(), &PageViewBase::requestTwoPages, pageLoader,
            &LoaderThreadBase::requestTwoPages);
    connect(view.data(), &PageViewBase::cancelPageRequest, pageLoader, &LoaderThreadBase::cancel);
    connect(view.data(), &PageViewBase::cancelTwoPagesRequest, pageLoader,
            &LoaderThreadBase::cancelTwoPages);

    setupContextMenu();

    if (sink) {
        jumpToPage(currpage, true);
    }

    showLens(actionLens->isChecked());
}

void ComicMainWindow::applyFullscreenSettings()
{
    if (fullscreenSettingsApplied) {
        return;
    }
    fullscreenSettingsApplied = true;
    savedToolbarState = toolBar->toggleViewAction()->isChecked() || toolBar->isVisible();

    if (cfg->fullScreenHideMenu())
        menuBar()->hide();
    if (cfg->fullScreenHideStatusbar())
        statusbar->hide();
    if (cfg->fullScreenHideToolbar()) {
        toolBar->toggleViewAction()->setChecked(false);
        toolBar->hide();
    }
}

void ComicMainWindow::restoreAfterFullscreen()
{
    if (!fullscreenSettingsApplied) {
        return;
    }
    fullscreenSettingsApplied = false;
    menuBar()->show();
    if (actionToggleStatusbar->isChecked())
        statusbar->show();
    if (!toolBar->isVisible()) {
        toolBar->toggleViewAction()->setChecked(savedToolbarState);
        if (savedToolbarState)
            toolBar->show();
    }
}

void ComicMainWindow::enableComicBookActions(bool f)
{
    //
    // file menu
    const bool x = f && sink && sink->supportsNext();
    actionClose->setEnabled(f);
    actionShowInfo->setEnabled(f);
    actionOpenNext->setEnabled(x);
    actionOpenPrevious->setEnabled(x);
    actionSavePageAs->setEnabled(x);
    actionPrint->setEnabled(x);

    //
    // view menu
    actionRotateRight->setEnabled(f);
    actionRotateLeft->setEnabled(f);
    actionNoRotation->setEnabled(f);
    actionLens->setEnabled(f);

    //
    // lens
    zoomgrp->setEnabled(f);
    action200->setEnabled(f);
    action300->setEnabled(f);
    action400->setEnabled(f);
    action800->setEnabled(f);

    //
    // navigation menu
    actionLastPage->setEnabled(f);
    actionFirstPage->setEnabled(f);
    actionJumpToPage->setEnabled(f);
    actionNextPage->setEnabled(f);
    actionPreviousPage->setEnabled(f);
    actionBackwardPage->setEnabled(f);
    actionForwardPage->setEnabled(f);
    actionPageTop->setEnabled(f);
    actionPageBottom->setEnabled(f);
    actionNextFrame->setEnabled(f && actionFrameView->isChecked());
    actionPreviousFrame->setEnabled(f && actionFrameView->isChecked());

    //
    // bookmarks menu
    actionSetBookmark->setEnabled(f);
    actionRemoveBookmark->setEnabled(f);
}

void ComicMainWindow::dragEnterEvent(QDragEnterEvent *e)
{
    if (e->mimeData()->hasUrls())
        e->acceptProposedAction();
}

void ComicMainWindow::dropEvent(QDropEvent *e)
{
    const QList<QUrl> urls = e->mimeData()->urls();
    if (!urls.isEmpty())
        open(urls.at(0).toLocalFile(), 0);
}

void ComicMainWindow::keyPressEvent(QKeyEvent *e)
{
    if ((e->key() >= Qt::Key_1) && (e->key() <= Qt::Key_9)) {
        e->accept();
        showJumpToPage(e->text());
    } else
        QMainWindow::keyPressEvent(e);
}

void ComicMainWindow::closeEvent(QCloseEvent *e)
{
    return (!cfg->confirmExit() || confirmExit()) ? e->accept() : e->ignore();
}

void ComicMainWindow::showEvent(QShowEvent *e)
{
    QMainWindow::showEvent(e);
    // the native window exists from the first show: follow its screen from now on
    if (QWindow *w = windowHandle()) {
        connect(w, &QWindow::screenChanged, this, &ComicMainWindow::windowScreenChanged,
                Qt::UniqueConnection);
        windowScreenChanged(w->screen()); // a comic may have been opened before the first show
    }
}

void ComicMainWindow::windowScreenChanged(QScreen *screen)
{
    // e.g. PDF pages: render them again for the new screen's resolution
    if (sink && sink->setRenderScreen(screen)) {
        reloadPage();
    }
}

void ComicMainWindow::changeEvent(QEvent *e)
{
    QMainWindow::changeEvent(e);
    //
    // full screen can start from the menu, the shortcut, or the window system
    // (e.g. the green title bar button on macOS): apply the settings for all
    if (e->type() == QEvent::WindowStateChange) {
        const Qt::WindowStates old = static_cast<QWindowStateChangeEvent *>(e)->oldState();
        if (isFullScreen() && !(old & Qt::WindowFullScreen)) {
            applyFullscreenSettings();
        } else if (!isFullScreen() && (old & Qt::WindowFullScreen)) {
            restoreAfterFullscreen();
        }
    }
}

bool ComicMainWindow::confirmExit()
{
    return QMessageBox::question(this, tr("Leave QComicBook?"),
                                 tr("Do you really want to quit QComicBook?"), QMessageBox::Yes,
                                 QMessageBox::No)
            == QMessageBox::Yes;
}

void ComicMainWindow::thumbnailsWindowShown()
{
    if (sink) {
        int max = sink->numOfImages();
        for (int i = 0; i < max; i++) {
            if (!thumbswin->view()->isLoaded(i)) {
                thumbnailLoader->request(i);
            }
        }
    }
}

void ComicMainWindow::repairDockLayout()
{
    //
    // dock layouts saved by older versions may leave the page view almost
    // no room next to the thumbnails window; give the view its room back
    if (thumbswin->isFloating()) {
        return;
    }
    const Qt::DockWidgetArea area = dockWidgetArea(thumbswin);
    if (area == Qt::LeftDockWidgetArea || area == Qt::RightDockWidgetArea) {
        if (viewStack->width() < width() / 4) {
            _DEBUG << "thumbnails window too wide, resizing";
            resizeDocks({ thumbswin.data() }, { width() / 4 }, Qt::Horizontal);
        }
    } else if (area == Qt::TopDockWidgetArea || area == Qt::BottomDockWidgetArea) {
        if (viewStack->height() < height() / 4) {
            _DEBUG << "thumbnails window too high, resizing";
            resizeDocks({ thumbswin.data() }, { height() / 4 }, Qt::Vertical);
        }
    }
}

void ComicMainWindow::toggleScrollbars(bool f)
{
    cfg->scrollbarsVisible(f);
    view->enableScrollbars(f);
}

void ComicMainWindow::toggleContinousView(bool f)
{
    cfg->continuousScrolling(f);
    setupComicImageView();
}

void ComicMainWindow::toggleTwoPages(bool f)
{
    actionMangaMode->setDisabled(!f);
    cfg->twoPagesMode(f);
    view->setTwoPagesMode(f);
}

void ComicMainWindow::toggleJapaneseMode(bool f)
{
    cfg->japaneseMode(f);
    view->setMangaMode(f);
}

void ComicMainWindow::setPageSize(QAction *action)
{
    Size size;

    if (action == actionFitWidth) {
        size = FitWidth;
    } else if (action == actionFitHeight) {
        size = FitHeight;
    } else if (action == actionBestFit) {
        size = BestFit;
    } else if (action == actionWholePage) {
        size = WholePage;
    } else //actionOriginalSize
    {
        size = Original;
    }
    cfg->pageSize(size);
    view->setSize(size);
}

void ComicMainWindow::setLensZoom(QAction *action)
{
    if (view) {
        view->setLensZoom(action->data().toDouble());
    }
}

void ComicMainWindow::showLens(bool f)
{
    QAction *lzoom = zoomgrp->checkedAction();
    if (view && lzoom) {
        view->showLens(f, lzoom->data().toDouble());
    }
}

void ComicMainWindow::reloadPage()
{
    if (sink) {
        jumpToPage(currpage, true);
    }
}

void ComicMainWindow::updateCaption()
{
    QString c = "QComicBook";
    if (sink) {
        c += " - " + sink->getName();
    }
    setWindowTitle(c);
}

void ComicMainWindow::recentSelected(const QString &fname)
{
    QFileInfo finfo(fname);
    if (!finfo.exists()) {
        menuRecentFiles->remove(fname);
    }
    open(fname, 0);
}

void ComicMainWindow::pageLoaded(const Page &page)
{
    _DEBUG << page.getNumber();
    if (currpage == page.getNumber()) {
        statusbar->setImageInfo(&page);
    }
}

void ComicMainWindow::pageLoaded(const Page &page1, const Page &page2)
{
    _DEBUG << page1.getNumber() << ", " << page2.getNumber();
    if (currpage == page1.getNumber() || currpage == page2.getNumber()) {
        statusbar->setImageInfo(&page1, &page2);
    }
}

void ComicMainWindow::sinkReady(const QString &path)
{
    _DEBUG;
    statusbar->setShown(
            actionToggleStatusbar->isChecked()
            && !(isFullScreen()
                 && cfg->fullScreenHideStatusbar())); //applies back user's statusbar&toolbar preferences
    //toolbar->setShown(actiontoggleToolbar->isOn() && !(isFullScreen() && cfg->fullScreenHideToolbar()));

    menuRecentFiles->add(path);

    enableComicBookActions(true);
    updateCaption();
    statusbar->setName(sink->getFullName());

    //
    // laying out the new pages can scroll Continuous view and report
    // another page as current, so keep the page the comic was opened at
    const int startPage = currpage;
    view->setNumOfPages(sink->numOfImages()); //FIXME
    thumbswin->view()->setPages(sink->numOfImages());

    //
    // request thumbnails for all pages
    if (thumbswin->isVisible()) {
        thumbnailLoader->request(0, sink->numOfImages());
    }

    jumpToPage(startPage, true);

    const bool hasdesc = (sink->getDescription().count() > 0);
    actionShowInfo->setDisabled(!hasdesc);

    if (hasdesc && cfg->autoInfo())
        showInfo();
}

void ComicMainWindow::sinkError(int code)
{
    statusbar->setShown(
            actionToggleStatusbar->isChecked()
            && !(isFullScreen()
                 && cfg->fullScreenHideStatusbar())); //applies back user's statusbar&toolbar preferences
    //toolbar->setShown(actiontoggleToolbar->isOn() && !(isFullScreen() && cfg->fullScreenHideToolbar()));

    QString msg;
    switch (code) {
    case SINKERR_EMPTY:
        msg = tr("no images found");
        break;
    case SINKERR_UNKNOWNFILE:
        msg = tr("unknown archive");
        break;
    case SINKERR_ACCESS:
        msg = tr("can't access directory");
        break;
    case SINKERR_NOTFOUND:
        msg = tr("file/directory not found");
        break;
    case SINKERR_NOTSUPPORTED:
        msg = tr("archive not supported");
        break;
    case SINKERR_ARCHEXIT:
        msg = tr("archive extractor exited with error");
        break;
    default:
        break;
    }
    QMessageBox::critical(this, tr("QComicBook error"), tr("Error opening comicbook") + ": " + msg,
                          QMessageBox::Ok, QMessageBox::NoButton);
    closeSink();
}

void ComicMainWindow::browseDirectory()
{
    const QString dir = QFileDialog::getExistingDirectory(this, tr("Choose a directory"), lastdir);
    if (!dir.isEmpty())
        open(dir, 0);
}

void ComicMainWindow::browseArchive()
{
    const QString file = QFileDialog::getOpenFileName(
            this, tr("Choose a file"), lastdir,
            "Archives (" + ArchiversConfiguration::instance().supportedOpenExtensions().join(" ")
                    + " *.pdf);;All files (*)");
    if (!file.isEmpty())
        open(file, 0);
}

void ComicMainWindow::open(const QString &path, int page)
{
    const QFileInfo f(path);
    const QString fullname = f.absoluteFilePath();

    if (sink && sink->getFullName() == fullname) //trying to open same dir?
        return;

    lastdir = f.absolutePath();
    currpage = page;

    closeSink();

    sink = ImgSinkFactory::instance().createImgSink(path);
    sink->setCacheSize(cfg->cacheSize() * 1024 * 1024, cfg->cacheAutoAdjust());
    sink->setRenderScreen(screen()); // e.g. PDF pages for this window's screen

    pageLoader->setSink(sink);
    thumbnailLoader->setSink(sink);
    thumbnailLoader->setUseCache(cfg->cacheThumbnails());

    connect(sink.data(), &ImgSink::progress, statusbar, &StatusBar::setProgress);

    statusbar->setShown(
            true); //ensures status bar is visible when opening regardless of user settings

    int status = sink->open(fullname);
    if (status)
        sinkError(status);
    else
        sinkReady(fullname);
}

void ComicMainWindow::openNext()
{
    if (sink && sink->supportsNext()) {
        QString fname = sink->getNext();
        if (!fname.isEmpty())
            open(fname, 0);
    }
}

void ComicMainWindow::openPrevious()
{
    if (sink && sink->supportsNext()) {
        QString fname = sink->getPrevious();
        if (!fname.isEmpty())
            open(fname, 0);
    }
}

void ComicMainWindow::toggleFullScreen()
{
    // changeEvent() hides and restores the bars
    if (isFullScreen()) {
        exitFullscreen();
    } else {
        showFullScreen();
    }
}

void ComicMainWindow::exitFullscreen()
{
    if (isFullScreen()) {
        showNormal();
    }
}

void ComicMainWindow::nextPage()
{
    _DEBUG;
    const int n(view->nextPage(currpage));
    if (n >= 0) {
        jumpToPage(n);
    }
}

void ComicMainWindow::prevPage()
{
    _DEBUG;
    const int n(view->previousPage(currpage));
    if (n >= 0) {
        jumpToPage(n);
    }
}

void ComicMainWindow::prevFrame()
{
    _DEBUG;
    view->prevFrame();
}

void ComicMainWindow::nextFrame()
{
    _DEBUG;
    view->nextFrame();
}

void ComicMainWindow::prevPageBottom()
{
    if (currpage > 0) {
        jumpToPage(view->previousPage(currpage));
        view->scrollToBottom();
    }
}

void ComicMainWindow::firstPage()
{
    jumpToPage(0);
}

void ComicMainWindow::lastPage()
{
    if (sink) {
        jumpToPage(sink->numOfImages() - 1);
    }
}

void ComicMainWindow::forwardPages()
{
    jumpToPage(currpage + 5);
}

void ComicMainWindow::backwardPages()
{
    jumpToPage(currpage - 5);
}

void ComicMainWindow::jumpToPage(int n, bool force)
{
    _DEBUG;
    if (!sink) {
        return;
    }
    if (n >= sink->numOfImages()) {
        n = sink->numOfImages() - 1;
    }
    if (n < 0) {
        n = 0;
    }

    if (!actionTogglePreserveRotation->isChecked()) {
        view->properties().setAngle(None, false);
    }
    if ((n != currpage) || force) {
        view->gotoPage(n);
    }
}

void ComicMainWindow::currentPageChanged(int n)
{
    _DEBUG << n;

    currpage = n;
    const QString page =
            tr("Page") + " " + QString::number(n + 1) + "/" + QString::number(sink->numOfImages());
    pageinfo->setText(page);
    statusbar->setPage(n + 1, sink->numOfImages());

    //
    // enable or disable next/prev/backward/forward page actions if first/last page shown
    if (sink == nullptr || view->nextPage(n) < 0) {
        actionNextPage->setDisabled(true);
        actionForwardPage->setDisabled(true);
    } else {
        actionNextPage->setDisabled(false);
        actionForwardPage->setDisabled(false);
    }
    if (sink == nullptr || view->previousPage(n) < 0) {
        actionPreviousPage->setDisabled(true);
        actionBackwardPage->setDisabled(true);
    } else {
        actionPreviousPage->setDisabled(false);
        actionBackwardPage->setDisabled(false);
    }

    thumbswin->view()->scrollToPage(n);
}

void ComicMainWindow::showInfo()
{
    if (sink) {
        ComicBookInfo *i = new ComicBookInfo(this, *sink, cfg->infoFont());
        i->show();
    }
}

void ComicMainWindow::showSysInfo()
{
    SystemInfoDialog sysinfo(this);
    sysinfo.exec();
}

void ComicMainWindow::showAbout()
{
    AboutDialog *win =
            new AboutDialog(this, "About QComicBook",
                            "QComicBook " VERSION " - comic book viewer<br>"
                            "Copyright (C) 2005-2016 Pawel Stolowski, 2026 Valerio Perticone<br>"
                            "Released under the GNU General Public License version 2<br><br>"
                            "Original project: <a "
                            "href=\"https://github.com/stolowski/QComicBook\">https://github.com/"
                            "stolowski/QComicBook</a><br>"
                            "Current project: <a "
                            "href=\"https://github.com/valepert/QComicBook\">https://github.com/"
                            "valepert/QComicBook</a>",
                            QPixmap(":/images/qcomicbook-splash.png"));
    win->show();
}

void ComicMainWindow::showConfigDialog()
{
    ComicBookCfgDialog *d = new ComicBookCfgDialog(this, cfg);
    connect(d, &ComicBookCfgDialog::displaySettingsChanged, this,
            &ComicMainWindow::reconfigureDisplay);
    d->show();
}

void ComicMainWindow::showJumpToPage(const QString &number)
{
    if (sink) {
        GoToPageWidget win(this, number.toInt(), sink->numOfImages());
        connect(&win, &GoToPageWidget::pageSelected, this, [this](int n) { jumpToPage(n); });
        win.exec();
    }
}

void ComicMainWindow::showAboutQt()
{
    QApplication::aboutQt();
}

void ComicMainWindow::closeSink()
{
    _DEBUG;

    enableComicBookActions(false);

    if (sink) {
        frameDetect->clear();
        pageLoader->cancelAll();
        pageLoader->setSink();
        thumbnailLoader->cancelAll();
        thumbnailLoader->setSink();
        sink.clear();
    }
    view->clear();
    thumbswin->view()->clear();
    updateCaption();
    statusbar->clear();
}

void ComicMainWindow::setBookmark()
{
    _DEBUG;

    if (sink)
        bookmarks->set(sink->getFullName(), currpage);
}

void ComicMainWindow::removeBookmark()
{
    _DEBUG;
    if (sink && bookmarks->exists(sink->getFullName())
        && QMessageBox::question(this, tr("Removing bookmark"),
                                 tr("Do you really want to remove bookmark\nfor this comic book?"),
                                 QMessageBox::Yes, QMessageBox::No)
                == QMessageBox::Yes)
        bookmarks->remove(sink->getFullName());
}

void ComicMainWindow::openBookmarksManager()
{
    BookmarkManager *win = new BookmarkManager(this, bookmarks);
    win->show();
}

void ComicMainWindow::savePageAs()
{
    if (sink && (sink->numOfImages() > 0)) {
        const QString msg = tr("Save image as");
        int cnt = view->visiblePages();
        for (int i = 0; i < cnt; i++) {
            QString tmpmsg(msg);
            if (cnt > 1) {
                tmpmsg += " (" + tr("page") + " " + QString::number(currpage + i + 1) + ")";
            }
            QString fname =
                    QFileDialog::getSaveFileName(this, tmpmsg, QString(), "Images (*.jpg *.png)");
            if (fname.isEmpty()) {
                break;
            }
            int result;
            const Page img = sink->getImage(currpage + i, result);
            if (result != 0
                || !img.getImage().save(fname)) //TODO: overwrite and default format (jpeg)
            {
                QMessageBox::critical(this, tr("QComicBook error"), tr("Error saving image"),
                                      QMessageBox::Ok, QMessageBox::NoButton);
                break; //do not attempt to save second image
            }
        }
    }
}

void ComicMainWindow::openPrintDialog()
{
    QPrintDialog printdlg(printer.data(), this);
    printdlg.setMinMax(1, sink->numOfImages());
    if (printdlg.exec() == QDialog::Accepted) {
        PrintProgressDialog *progressdlg = new PrintProgressDialog(this);
        printThread = new PrinterThread(sink, printer, printdlg.printRange(), printdlg.fromPage(),
                                        printdlg.toPage());
        connect(printThread, &PrinterThread::printing, progressdlg, &PrintProgressDialog::setPage);
        connect(printThread, &QThread::finished, progressdlg, &QWidget::close);
        connect(printThread, &QThread::finished, this, &ComicMainWindow::printingFinished);
        connect(progressdlg, &PrintProgressDialog::abort, printThread, &PrinterThread::abort);
        progressdlg->show();
        printThread->start();
    }
}

void ComicMainWindow::bookmarkSelected(QAction *action)
{
    _DEBUG;

    Bookmark b;
    if (bookmarks->get(action, b)) {
        if (b.getName() != QString()) {
            QString fname = b.getName();
            if (sink && fname == sink->getFullName()) //is this comicbook already opened?
            {
                jumpToPage(b.getPage(), true); //if so, just jump to bookmarked page
                return;
            }

            QFileInfo finfo(fname);
            if (!finfo.exists()) {
                if (QMessageBox::question(this, tr("Comic book not found"),
                                          tr("Selected bookmark points to\nnon-existing comic "
                                             "book\nDo you want to remove it?"),
                                          QMessageBox::Yes, QMessageBox::No)
                    == QMessageBox::Yes)
                    bookmarks->remove(action);
                return;
            }
            open(fname, b.getPage());
        }
    }
}

void ComicMainWindow::changeViewType(QAction *action)
{
    _DEBUG;

    if (action == actionContinuousView) {
        cfg->viewType(Continuous);
    } else if (action == actionSimpleView) {
        cfg->viewType(Simple);
    } else // actionFrameView
    {
        cfg->viewType(Frame);
    }
    setupComicImageView();
}

void ComicMainWindow::saveSettings()
{
    _DEBUG;

    cfg->saveGeometry(this);
    cfg->saveDockLayout(this);
    cfg->lastDir(lastdir);
    cfg->recentlyOpened(menuRecentFiles->get());

    cfg->showStatusbar(actionToggleStatusbar->isChecked());

    bookmarks->save();
}

void ComicMainWindow::reconfigureDisplay()
{
    _DEBUG;

    view->setSmallCursor(cfg->smallCursor());
    view->showPageNumbers(cfg->embedPageNumbers());
    view->setBackground(cfg->background());
}

void ComicMainWindow::printingFinished()
{
    _DEBUG;

    printThread->deleteLater();
}
