// wkscreen - QtWebKit page shown full screen in its own QNX Screen window (software buffer, CPU paint).
// Usage: wkscreen URL [WIDTH HEIGHT [X Y]]   (default 1440x540 at 0,0, the emulator's display size)
// libscreen is opened at runtime: $BDFS_SCREEN_LIB if set (emulator sidecar wrapper), else libscreen.so.1.
// Control: write one command per update into /dev/shmem/wkscreen/cmd:
//   "dy N" scroll N steps (60 px), "scroll X Y" (pixels, a touch drag), "dx N", "focus N" (N links on, -N back: Tab / Shift+Tab), "click" (Enter on the
//   focused element), "url TEXT" (an address, or words: a search), "text TEXT" (into the focused field), "back",
//   "reload", "hide", "show", "quit", "bar I" (highlight toolbar button I, -1: none),
//   "ring N" / "ring press" (the controller: links and fields, then the toolbar; press works the selection).
//   "cursor X Y" (the controller's touch pad as a track pad: an arrow at window pixels, the page gets a mouse move,
//   so hover menus work; "tap X Y" clicks there), "cursor off" (no arrow).
//   $WK_STATUS (if set): the file gets "URL\nTITLE\n" after every load.
// Typing: the engine's own on-screen keyboard (osk.h). A tap on the toolbar's address opens it with the address line
// and the history (history.txt in $WK_STORE); a field of the page (tap, or press on it) or the Keyboard button opens it
// over the bottom of the page. While it is open, ring / press / tap / text / key go to it.
// The top kTop pixels are the header (house: Close, the page title, the clock); the bottom kBar pixels are the
// toolbar: Back, Reload, Home, the address (host and path), Keyboard, Close. The page sits between them.
// Close hides the window and creates /dev/shmem/browser/close: the Browser plugin then leaves its screen (the HMI
// back key does the same; the toolbar's Back only goes back a page).
// $WK_MEMORY_MB (default 360) caps the address space: a page too big for the unit ends the engine, not the system.
// <video>: this QtWebKit has no media engine. A script gives video elements play/pause/currentTime; the unit's own
// player (MME + Cinemo, through mmecli) plays the file. In the emulator its frames come from /dev/shmem/browser/video.raw
// (work/cinemo/vshim.c) and are drawn into the element's rectangle; on a car LayerManager shows Cinemo's window.
#include <QApplication>
#include <QImage>
#include <signal.h>
#include <pthread.h>
#include <cstring>
#include <QPainter>
#include <functional>
#include <QTimer>
#include <QTime>
#include <QPainterPath>
#include <QElapsedTimer>
#include <QFile>
#include <QDir>
#include <QFileInfo>
#include <QLocale>
#include <QSslConfiguration>
#include <QNetworkReply>
#include <QNetworkAccessManager>
#include <QNetworkCookieJar>
#include <QNetworkCookie>
#include <QXmlStreamReader>
#include <QRegularExpression>
#include "dashmux.h"
#include "osk.h"
#include <QSslError>
#include <QSslSocket>
#include <QSslCipher>
#include <QSslCertificate>
#include <QWebPage>
#include <QWebFrame>
#include <QWebSettings>
#include <QKeyEvent>
#include <QNetworkRequest>
#include <QMouseEvent>
#include <QFocusEvent>
#include <QUrlQuery>
#include <cstdio>
#include <cstdlib>
#include <dlfcn.h>
#include <sys/resource.h>
#include <unistd.h>
extern "C" pid_t spawn(const char *, int, const int[], const void *, char *const[], char *const[]);
extern "C" char **environ;
static pid_t qnx_spawn(const char *p, int n, const int *m, const void *i, char *const *a, char *const *e) { return spawn(p, n, m, i, a, e); }
#include <unistd.h>

namespace {

enum {
    PROP_BUFFER_SIZE = 5, PROP_FORMAT = 14, PROP_RENDER_BUFFERS = 37, PROP_SIZE = 40, PROP_STRIDE = 44,
    PROP_POINTER = 34, PROP_POSITION = 35, PROP_USAGE = 48, PROP_VISIBLE = 51, PROP_ZORDER = 52,
    FORMAT_RGBA8888 = 8, USAGE_READ_WRITE = 6, APPLICATION_CONTEXT = 0, APPLICATION_WINDOW = 0,
};

struct Screen {
    int (*create_context)(void **, int);
    int (*create_window_type)(void **, void *, int);
    int (*set_iv)(void *, int, const int *);
    int (*create_buffers)(void *, int);
    int (*get_window_pv)(void *, int, void **);
    int (*get_buffer_pv)(void *, int, void **);
    int (*get_buffer_iv)(void *, int, int *);
    int (*post)(void *, void *, int, const int *, int);
    void *context = nullptr, *window = nullptr, *buffer = nullptr;
    uchar *pixels = nullptr;
    int stride = 0, width = 0, height = 0;

    bool open(int w, int h, int x, int y)
    {
        const char *path = std::getenv("BDFS_SCREEN_LIB");
        void *lib = dlopen(path && *path ? path : "libscreen.so.1", RTLD_NOW);
        if (!lib) lib = dlopen("/usr/lib/libscreen.so.1", RTLD_NOW);
        if (!lib) { std::printf("screen: dlopen failed\n"); return false; }
#define SYM(field, name) if (!(*(void **)&field = dlsym(lib, name))) { std::printf("screen: no %s\n", name); return false; }
        SYM(create_context, "screen_create_context")
        SYM(create_window_type, "screen_create_window_type")
        SYM(set_iv, "screen_set_window_property_iv")
        SYM(create_buffers, "screen_create_window_buffers")
        SYM(get_window_pv, "screen_get_window_property_pv")
        SYM(get_buffer_pv, "screen_get_buffer_property_pv")
        SYM(get_buffer_iv, "screen_get_buffer_property_iv")
        SYM(post, "screen_post_window")
#undef SYM
        width = w; height = h;
        const int size[2] = { w, h }, format = FORMAT_RGBA8888, usage = USAGE_READ_WRITE, visible = 1, zorder = 100;
        if (create_context(&context, APPLICATION_CONTEXT) || create_window_type(&window, context, APPLICATION_WINDOW)) {
            std::printf("screen: context/window failed\n"); return false;
        }
        if (set_iv(window, PROP_FORMAT, &format) || set_iv(window, PROP_USAGE, &usage)
            || set_iv(window, PROP_BUFFER_SIZE, size) || set_iv(window, PROP_SIZE, size)) {
            std::printf("screen: window properties failed\n"); return false;
        }
        // 0,0 is where a new window is anyway; setting it would mark the window "placed" for the emulator's web
        // view, which then keeps the touches for itself instead of letting the unit's touch screen have them
        const int position[2] = { x, y };
        if (x || y)
            set_iv(window, PROP_POSITION, position);
        set_iv(window, PROP_ZORDER, &zorder);   // best effort: LayerManager decides the final order on a car
        set_iv(window, PROP_VISIBLE, &visible);
        if (create_buffers(window, 1) || get_window_pv(window, PROP_RENDER_BUFFERS, &buffer)
            || get_buffer_pv(buffer, PROP_POINTER, (void **)&pixels) || get_buffer_iv(buffer, PROP_STRIDE, &stride)
            || !pixels || stride < w * 4) {
            std::printf("screen: buffer failed\n"); return false;
        }
        std::printf("screen: window %dx%d stride %d\n", w, h, stride);
        return true;
    }

    void drawBar(QPainter &p, int top, int bar, int selected, const QString &address);
    void drawHeader(QPainter &p, int top);
    QString title;   // the page title in the header
    int top = 0;     // the header's height: the page starts there
    std::function<void(QPainter &)> keyboard;   // the on-screen keyboard, over the page and under the arrow
    QPoint cursor{-1, -1};   // the track pad arrow's tip, (-1, -1): none
    void drawCursor(QPainter &p) const
    {
        if (cursor.x() < 0) return;
        static const QPointF arrow[] = { {0, 0}, {0, 26}, {7, 20}, {12, 31}, {17, 29}, {12, 18}, {21, 18} };
        p.save();
        p.setRenderHint(QPainter::Antialiasing);
        p.translate(cursor);
        p.setPen(QPen(Qt::black, 2));
        p.setBrush(Qt::white);
        p.drawPolygon(arrow, int(sizeof arrow / sizeof arrow[0]));
        p.restore();
    }
    void setVisible(bool on) { const int v = on; set_iv(window, PROP_VISIBLE, &v); }

    QImage pageImage;   // the last page render: a new video frame alone does not render the page again
    QImage frameImage;  // the whole screen, composed before it goes to the window buffer

    void show(const QWebPage &page, bool pageChanged, int bar, int selected, const QString &address,
              const QImage &video = QImage(), const QRect &videoSource = QRect(), const QRect &videoRect = QRect(),
              const std::function<void(QPainter &)> &overlay = nullptr)
    {
        const int pageH = height - bar - top;
        if (pageChanged || pageImage.isNull()) {
            if (pageImage.size() != QSize(width, pageH)) pageImage = QImage(width, pageH, QImage::Format_RGB32);
            pageImage.fill(Qt::white);
            QPainter pp(&pageImage);
            page.mainFrame()->render(&pp, QRegion(0, 0, width, pageH));
        }
        // RGBA8888 in QNX Screen is a 0xAARRGGBB word in memory, the same as QImage::Format_RGB32
        // composed off screen, then copied: the shown buffer never has the page without the video over it (a flicker)
        if (frameImage.size() != QSize(width, height)) frameImage = QImage(width, height, QImage::Format_RGB32);
        QPainter p(&frameImage);
        p.drawImage(0, top, pageImage);
        p.save();                       // video, its controls and the keyboard are in page coordinates
        p.translate(0, top);
        p.setClipRect(0, 0, width, pageH);
        if (!video.isNull() && videoRect.isValid()) p.drawImage(videoRect, video, videoSource);
        if (overlay) overlay(p);
        p.setClipping(false);
        if (keyboard) keyboard(p);
        p.restore();
        if (top) drawHeader(p, top);
        if (bar) drawBar(p, height - bar, bar, selected, address);
        drawCursor(p);
        p.end();
        for (int y = 0; y < height; y++) std::memcpy(pixels + y * stride, frameImage.constScanLine(y), size_t(width) * 4);
        const int damage[4] = { 0, 0, width, height };
        post(window, buffer, 1, damage, 0);
    }
};

// Toolbar buttons, left to right: three square ones, the address over the free width, two square ones.
enum { kBarBack, kBarReload, kBarHome, kBarAddress, kBarKeyboard, kBarClose, kBarCount };
QRect barButton(int i, int width, int top, int bar)
{
    const int side = bar * 7 / 4;
    int x0 = i * side, x1 = x0 + side;
    if (i == kBarAddress) x1 = width - 2 * side;
    if (i > kBarAddress) { x0 = width - (kBarCount - i) * side; x1 = x0 + side; }
    return QRect(x0, top, x1 - x0, bar);
}

// A toolbar or header icon: strokes on a 24 x 24 grid, centred in r.
void drawIcon(QPainter &p, const QRect &r, int which)
{
    QPainterPath path;
    switch (which) {
    case kBarBack: path.moveTo(15, 5); path.lineTo(8, 12); path.lineTo(15, 19); break;
    case kBarReload:
        path.arcMoveTo(5, 5, 14, 14, 0); path.arcTo(5, 5, 14, 14, 0, 300);
        path.moveTo(19, 4); path.lineTo(19, 9); path.lineTo(14, 9); break;
    case kBarHome:
        path.moveTo(4, 11); path.lineTo(12, 4); path.lineTo(20, 11);
        path.moveTo(6, 9); path.lineTo(6, 20); path.lineTo(18, 20); path.lineTo(18, 9); break;
    case kBarKeyboard:
        path.addRoundedRect(2.5, 6, 19, 12, 1.5, 1.5);
        for (int k = 0; k < 4; k++) { path.moveTo(6 + 3.5 * k, 10); path.lineTo(7 + 3.5 * k, 10); }
        path.moveTo(7, 14); path.lineTo(17, 14); break;
    default: path.moveTo(6, 6); path.lineTo(18, 18); path.moveTo(18, 6); path.lineTo(6, 18); break;
    }
    const qreal k = r.height() * 0.5 / 24;
    p.save();
    p.translate(r.center().x() - 12 * k, r.center().y() - 12 * k);
    p.scale(k, k);
    p.setPen(QPen(QColor(0xe6, 0xe6, 0xe6), 1.8, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
    p.setBrush(Qt::NoBrush);
    p.drawPath(path);
    p.restore();
}

void Screen::drawBar(QPainter &p, int top, int bar, int selected, const QString &address)
{
    QLinearGradient shade(0, top, 0, top + bar);
    shade.setColorAt(0, QColor(0x2a, 0x2c, 0x2f));
    shade.setColorAt(1, QColor(0x15, 0x16, 0x18));
    p.fillRect(0, top, width, bar, shade);
    p.fillRect(0, top, width, 2, QColor(0x8d, 0x7a, 0x52));          // the thin gold line of the NBT bars
    p.setRenderHint(QPainter::Antialiasing, true);
    QFont f = p.font();
    f.setPixelSize(bar * 2 / 5);
    p.setFont(f);
    for (int i = 0; i < kBarCount; i++) {
        const QRect r = barButton(i, width, top + 2, bar - 2);
        if (i == selected) {                                           // the controller's focus: NBT blue
            p.fillRect(r, QColor(0x0d, 0x1a, 0x2b));
            p.setPen(QPen(QColor(0x2f, 0x8f, 0xff), 2));
            p.setBrush(Qt::NoBrush);
            p.drawRect(r.adjusted(1, 1, -2, -2));
        }
        p.fillRect(i < kBarAddress ? r.right() : r.left() - 1, r.top(), 1, r.height(), Qt::black);
        if (i != kBarAddress) { drawIcon(p, r, i); continue; }
        p.setPen(QColor(0x9a, 0xa3, 0xab));
        const QRect t = r.adjusted(24, 0, -24, 0);
        p.drawText(t, Qt::AlignCenter, p.fontMetrics().elidedText(address, Qt::ElideMiddle, t.width()));
    }
}

// The unit's own clock is not the car's time (00:xx after a boot, years off on some cars): the header shows a clock
// only after "clock <local seconds since 1970>" told the time the HMI shows; until then, none rather than a wrong one.
static bool g_haveClock = false;
static qint64 g_clockOffset = 0;              // seconds to add to the unit's clock

// The header, as on the head unit's own screens: the house on the left (it closes the browser), the page title in
// the middle, the clock on the right.
void Screen::drawHeader(QPainter &p, int height)
{
    p.fillRect(0, 0, width, height, Qt::black);
    p.setRenderHint(QPainter::Antialiasing, true);
    drawIcon(p, QRect(height / 4, 0, height, height), kBarHome);
    QFont f = p.font();
    f.setPixelSize(height * 9 / 20);
    p.setFont(f);
    p.setPen(QColor(0xe6, 0xe6, 0xe6));
    const QRect t(height * 3 / 2, 0, width - 3 * height, height);
    p.drawText(t, Qt::AlignCenter, p.fontMetrics().elidedText(title, Qt::ElideRight, t.width()));
    if (g_haveClock)
        p.drawText(QRect(width - height * 3 / 2 - 12, 0, height * 3 / 2, height), Qt::AlignVCenter | Qt::AlignRight,
                   QDateTime::fromSecsSinceEpoch(QDateTime::currentSecsSinceEpoch() + g_clockOffset, Qt::UTC)
                       .toString(QStringLiteral("H:mm")));
}

class Page : public QWebPage {
protected:
    void javaScriptConsoleMessage(const QString &msg, int line, const QString &src) override
    { std::printf("js: %s (%s:%d)\n", qPrintable(msg), qPrintable(src), line); }
};

// The page side of <video>: play/pause/currentTime/paused/duration/canPlayType on video elements (getters on
// HTMLElement.prototype that act only for <video>), events, a size from the width/height attributes, a click
// toggles play. wkscreen reads __nv.state() and answers with __nv.tick(time, playing).
const char kVideoScript[] = R"JS(
(function(){
 if (window.__nv) return;
 var nv = window.__nv = {seq:0, cmd:'', src:'', at:0, t:0, playing:false, el:null};
 var P = HTMLElement.prototype;
 function isV(e){ return e && e.tagName == 'VIDEO'; }
 function abs(u){ var a = document.createElement('a'); a.href = u; return a.href; }
 function src(v){
  var s = v.getAttribute('src');
  if (!s) { var so = v.getElementsByTagName('source');
   for (var i = 0; i < so.length && !s; i++) if (!so[i].type || /mp4/i.test(so[i].type)) s = so[i].getAttribute('src');
   // a DASH manifest: the engine joins its video and audio tracks for the player
   for (var i = 0; i < so.length && !s; i++) if (/dash|mpd/i.test((so[i].type || '') + (so[i].getAttribute('src') || ''))) s = so[i].getAttribute('src'); }
  if (!s) console.log('video: no playable source in ' + v.outerHTML.slice(0, 400));
  return s ? abs(s) : '';
 }
 function fire(v, n){ var e = document.createEvent('Event'); e.initEvent(n, false, false); v.dispatchEvent(e); }
 function req(v, c){ nv.el = v; nv.cmd = c; nv.seq++; }
 var play = P.play, pause = P.pause, cpt = P.canPlayType;
 P.play = function(){ if (!isV(this)) return play && play.apply(this, arguments);
  var s = src(this); if (nv.el != this || nv.src != s) nv.t = 0; nv.src = s; nv.playing = true; req(this, 'play'); fire(this, 'play'); };
 P.pause = function(){ if (!isV(this)) return pause && pause.apply(this, arguments);
  if (nv.el == this && nv.playing) { nv.playing = false; req(this, 'pause'); fire(this, 'pause'); } };
 P.canPlayType = function(t){ if (!isV(this)) return cpt ? cpt.apply(this, arguments) : '';
  return /mp4|avc|h264|aac/i.test(t) ? 'probably' : ''; };
 function prop(n, get, set){ var d = {configurable:true, get:function(){ return isV(this) ? get.call(this) : undefined; }};
  if (set) d.set = function(x){ if (isV(this)) set.call(this, x); }; Object.defineProperty(P, n, d); }
 prop('currentTime', function(){ return nv.el == this ? nv.t : 0; },
  function(x){ nv.src = src(this); nv.at = +x || 0; nv.t = nv.at; req(this, 'seek'); fire(this, 'seeked'); });
 prop('paused', function(){ return nv.el != this || !nv.playing; });
 prop('duration', function(){ return nv.el == this && nv.dur ? nv.dur : NaN; });
 prop('readyState', function(){ return 4; });
 function size(v){
  if (v.__nvs) return; v.__nvs = 1;
  var cs = getComputedStyle(v);
  if (cs.display == 'inline') v.style.display = 'inline-block';
  if (!v.offsetWidth) v.style.width = (v.getAttribute('width') || 640) + 'px';
  if (!v.offsetHeight) v.style.height = (v.getAttribute('height') || Math.round(v.offsetWidth * 9 / 16)) + 'px';
  if (cs.backgroundColor == 'transparent' || cs.backgroundColor == 'rgba(0, 0, 0, 0)') v.style.background = '#000';
  v.style.overflow = 'hidden'; v.style.fontSize = '0';
  if (v.hasAttribute('autoplay')) v.play();
 }
 nv.state = function(){
  var vs = document.getElementsByTagName('video');
  for (var i = 0; i < vs.length; i++) size(vs[i]);
  var r = nv.el && nv.el.parentNode ? nv.el.getBoundingClientRect() : null;
  return [nv.seq, nv.cmd, nv.at, r ? Math.round(r.left) : 0, r ? Math.round(r.top) : 0,
          r ? Math.round(r.width) : 0, r ? Math.round(r.height) : 0, nv.src].join('|');
 };
 nv.tick = function(t, playing, dur){
  if (!nv.el) return;
  if (dur && dur != nv.dur) { nv.dur = dur; fire(nv.el, 'durationchange'); fire(nv.el, 'loadedmetadata'); }
  if (playing && !nv.playing) { nv.playing = true; fire(nv.el, 'play'); }
  nv.t = t; fire(nv.el, 'timeupdate');
  if (!playing && nv.playing) { nv.playing = false; fire(nv.el, 'pause'); if (dur && t >= dur - 0.5) fire(nv.el, 'ended'); }
 };
 document.addEventListener('click', function(e){
  for (var v = e.target; v && !isV(v); v = v.parentNode);
  if (v) (nv.el == v && nv.playing) ? v.pause() : v.play();
 }, true);
})();
)JS";

// The unit's player through mmecli (one process, commands on its stdin) and the frames the emulator shim writes.
struct Video {
    int mme = -1;             // the pipe to mmecli -u: commands on its stdin (this Qt has no QProcess)
    QString src;              // what MME plays now
    bool playing = false;
    int seq = 0;              // the page's last request
    QRect rect;               // the element, in page-viewport pixels
    QElapsedTimer clock;
    qint64 base = 0;          // position (ms) when the clock started
    quint32 frameSeq = 0;
    QByteArray raw;
    QImage image;
    QRect source;

    void send(const QByteArray &s)
    {
        std::printf("mme< %s", s.constData());
        for (int tries = 0; tries < 2; tries++) {
            if (mme < 0) {
                int fds[2];
                if (pipe(fds) != 0) return;
                signal(SIGPIPE, SIG_IGN);
                char *const args[] = {(char *)"mmecli", (char *)"-T", (char *)"3000", (char *)"-c", (char *)"/dev/mme/zone1", (char *)"-u", nullptr};
                const int map[3] = {fds[0], 1, 2};          // the child gets only these: the pipe as stdin, our log
                long inherit[64] = {0};
                if (qnx_spawn("/opt/mm/bin/mmecli", 3, map, inherit, args, environ) < 0) std::printf("mme: mmecli did not start\n");
                close(fds[0]);
                mme = fds[1];
            }
            if (write(mme, s.constData(), s.size()) == s.size()) return;
            close(mme);                                    // mmecli ended: start it again once
            mme = -1;
        }
    }
    // A web video is fetched by the engine itself (its cookies: a site's bot check lets the page in, not the player)
    // into RAM, and the player gets the file once the first part is in. MP4s for the web keep their index in front.
    QNetworkAccessManager *net = nullptr;
    QNetworkReply *download = nullptr, *tracks[2] = {nullptr, nullptr};
    DashMux *mux = nullptr;
    QFile file;
    qint64 got = 0;
    bool started = false;     // MME got play_file
    double duration = 0;      // seconds, from the MP4 header (mvhd)
    qint64 controlsUntil = 0; // the controls over the video stay this long after a touch (ms on uptime)
    QElapsedTimer uptime;
    double startAt = 0;
    static constexpr qint64 kStartBytes = 3 << 20, kMaxBytes = 200 << 20;

    double time() const
    {
        const double t = started ? (base + (playing ? clock.elapsed() : 0)) / 1000.0 : startAt;
        return duration > 0 && t > duration ? duration : t;
    }
    // the movie header: timescale + duration (an MP4 for the web keeps it in front)
    static double mp4Duration(const QByteArray &head)
    {
        const int i = head.indexOf("mvhd");
        if (i < 4 || head.size() < i + 36) return 0;
        const uchar *b = (const uchar *)head.constData() + i + 4;
        auto be32 = [](const uchar *q) { return quint32(q[0]) << 24 | quint32(q[1]) << 16 | quint32(q[2]) << 8 | q[3]; };
        if (b[0] == 1) { const quint32 ts = be32(b + 20); return ts ? (double(be32(b + 24)) * 4294967296.0 + be32(b + 28)) / ts : 0; }
        const quint32 ts = be32(b + 12);
        return ts ? double(be32(b + 16)) / ts : 0;
    }
    // the end of the movie: the player stops, the page gets "ended"
    void checkEnd()
    {
        if (playing && started && duration > 0 && time() >= duration) {
            base = qint64(duration * 1000);
            playing = false;
            controlsUntil = 0;
        }
    }
    bool controlsShown() const { return !src.isEmpty() && (!playing || uptime.elapsed() < controlsUntil); }
    QRect controlsRect() const { return QRect(rect.left(), rect.bottom() - 51, rect.width(), 52); }
    QRect buttonRect() const { const QRect c = controlsRect(); return QRect(c.left(), c.top(), 64, c.height()); }
    QRect seekRect() const { const QRect c = controlsRect(); return QRect(c.left() + 76, c.top(), c.width() - 76 - 150, c.height()); }
    void drawControls(QPainter &p) const
    {
        if (!controlsShown() || rect.width() < 260 || rect.height() < 80) return;
        const QRect c = controlsRect(), b = buttonRect(), sk = seekRect();
        p.fillRect(c, QColor(0, 0, 0, 170));
        p.setRenderHint(QPainter::Antialiasing, true);
        p.setPen(Qt::NoPen);
        p.setBrush(QColor(0xf0, 0xf0, 0xf0));
        const QPoint m = b.center();
        if (playing) { p.drawRect(m.x() - 11, m.y() - 13, 8, 26); p.drawRect(m.x() + 3, m.y() - 13, 8, 26); }
        else { const QPoint tri[3] = { {m.x() - 9, m.y() - 15}, {m.x() - 9, m.y() + 15}, {m.x() + 15, m.y()} }; p.drawPolygon(tri, 3); }
        const int y = sk.center().y();
        p.setBrush(QColor(0x60, 0x60, 0x60));
        p.drawRoundedRect(QRect(sk.left(), y - 4, sk.width(), 8), 4, 4);
        const double f = duration > 0 ? qBound(0.0, time() / duration, 1.0) : 0;
        p.setBrush(QColor(0x3d, 0x8b, 0xff));
        p.drawRoundedRect(QRect(sk.left(), y - 4, int(sk.width() * f), 8), 4, 4);
        p.setBrush(QColor(0xf0, 0xf0, 0xf0));
        p.drawEllipse(QPoint(sk.left() + int(sk.width() * f), y), 10, 10);
        auto mmss = [](double t) { const int s = int(t); return QStringLiteral("%1:%2").arg(s / 60).arg(s % 60, 2, 10, QLatin1Char('0')); };
        QFont font = p.font();
        font.setPixelSize(20);
        p.setFont(font);
        p.setPen(QColor(0xf0, 0xf0, 0xf0));
        p.drawText(QRect(sk.right() + 10, c.top(), 140, c.height()), Qt::AlignVCenter | Qt::AlignLeft,
                   mmss(time()) + (duration > 0 ? QStringLiteral(" / ") + mmss(duration) : QString()));
    }
    // a touch on the video: the first shows the controls, then the button toggles, the bar seeks, the picture toggles.
    // Returns false when the touch is not on a playing video (the page gets it).
    bool touch(const QPoint &at)
    {
        if (src.isEmpty() || !rect.contains(at)) return false;
        const bool shown = controlsShown();
        controlsUntil = uptime.elapsed() + 4000;
        if (!shown) return true;
        if (seekRect().adjusted(0, -10, 0, 10).contains(at) && duration > 0) {
            const QRect sk = seekRect();
            const double t = qBound(0.0, double(at.x() - sk.left()) / sk.width(), 1.0) * duration;
            seek(src, t);
            return true;
        }
        if (playing) pause(); else play(src, time());
        return true;
    }
    void startPlayer(const QString &path)
    {
        started = true;
        send("newtrksession f \"select fid from library where msid=2\"\nsettrksession %t\nplay_file 2 " + path.toUtf8() + "\n");
        base = 0;
        if (startAt > 0.5) { base = qint64(startAt * 1000); send("seektotime " + QByteArray::number(base) + "\n"); }
        if (!playing) send("pause\n");
        clock.start();
    }
    void endDownload()
    {
        for (QNetworkReply **r : {&download, &tracks[0], &tracks[1]})
            if (*r) { (*r)->disconnect(); (*r)->abort(); (*r)->deleteLater(); *r = nullptr; }
        delete mux;
        mux = nullptr;
        if (file.isOpen()) file.close();
        if (!file.fileName().isEmpty()) file.remove();
    }
    bool openFile()
    {
        endDownload();
        static int n = 0;
        file.setFileName(QStringLiteral("/dev/shmem/browser/web-%1.mp4").arg(++n));
        if (!file.open(QIODevice::WriteOnly | QIODevice::Truncate)) { std::printf("video: no room for the file\n"); return false; }
        got = 0;
        return true;
    }
    // the joined DASH output so far into the file; the player starts once enough is in
    void written(const QByteArray &d)
    {
        if (d.isEmpty()) return;
        file.write(d);
        file.flush();
        got += d.size();
        if (got > kMaxBytes) { std::printf("video: over %lld MB, cut\n", kMaxBytes >> 20); endDownload(); return; }
        if (!started && got >= kStartBytes) startPlayer(file.fileName());
    }
    static double isoDuration(const QString &v)   // PT1H2M3.5S
    {
        const QRegularExpressionMatch m = QRegularExpression(QStringLiteral("PT(?:([\\d.]+)H)?(?:([\\d.]+)M)?(?:([\\d.]+)S)?")).match(v);
        return m.hasMatch() ? m.captured(1).toDouble() * 3600 + m.captured(2).toDouble() * 60 + m.captured(3).toDouble() : 0;
    }
    // a DASH manifest: one AVC video track (the highest up to $WK_VIDEO_HEIGHT, default 480) and one AAC audio track
    void fetchDash(const QUrl &mpd)
    {
        endDownload();
        std::printf("video: manifest %s\n", qPrintable(mpd.toString().left(120)));
        QNetworkRequest rq(mpd);
        rq.setAttribute(QNetworkRequest::FollowRedirectsAttribute, true);
        download = net->get(rq);
        QNetworkReply *r = download;
        QObject::connect(r, &QNetworkReply::finished, [this, r, mpd] {
            const QByteArray xml = r->readAll();
            download = nullptr;
            r->deleteLater();
            const int maxH = qEnvironmentVariableIsSet("WK_VIDEO_HEIGHT") ? qEnvironmentVariableIntValue("WK_VIDEO_HEIGHT") : 480;
            QXmlStreamReader x(xml);
            QString setMime, mime, codecs, best[2];
            int height = 0, bw = 0, bestH = -1, bestBw[2] = {0, 0};
            bool inRep = false;
            while (!x.atEnd()) {
                x.readNext();
                if (x.isStartElement()) {
                    const QXmlStreamAttributes a = x.attributes();
                    if (x.name() == QLatin1String("MPD")) duration = isoDuration(a.value(QLatin1String("mediaPresentationDuration")).toString());
                    else if (x.name() == QLatin1String("AdaptationSet")) setMime = a.value(QLatin1String("mimeType")).toString();
                    else if (x.name() == QLatin1String("Representation")) {
                        inRep = true;
                        mime = a.hasAttribute(QLatin1String("mimeType")) ? a.value(QLatin1String("mimeType")).toString() : setMime;
                        codecs = a.value(QLatin1String("codecs")).toString();
                        height = a.value(QLatin1String("height")).toInt();
                        bw = a.value(QLatin1String("bandwidth")).toInt();
                    } else if (x.name() == QLatin1String("BaseURL") && inRep) {
                        const QString u = mpd.resolved(QUrl(x.readElementText().trimmed())).toString();
                        if (mime == QLatin1String("video/mp4") && codecs.startsWith(QLatin1String("avc1")) && height <= maxH
                            && (height > bestH || (height == bestH && bw < bestBw[0]))) { best[0] = u; bestH = height; bestBw[0] = bw; }
                        if (mime == QLatin1String("audio/mp4") && codecs.startsWith(QLatin1String("mp4a")) && bw <= 200000 && bw > bestBw[1]) { best[1] = u; bestBw[1] = bw; }
                    }
                } else if (x.isEndElement() && x.name() == QLatin1String("Representation")) inRep = false;
            }
            std::printf("video: manifest %d bytes, video %dp, audio %d bit/s, %.0f s\n", xml.size(), bestH, bestBw[1], duration);
            if (best[0].isEmpty() || best[1].isEmpty()) { fallback(mpd); return; }
            if (!openFile()) return;
            mux = new DashMux;
            for (int s = 0; s < 2; s++) {
                QNetworkRequest q{QUrl(best[s])};
                q.setAttribute(QNetworkRequest::FollowRedirectsAttribute, true);
                QNetworkReply *t = tracks[s] = net->get(q);
                QObject::connect(t, &QNetworkReply::readyRead, [this, t, s] {
                    if (!mux) return;
                    mux->push(s, t->readAll());
                    if (mux->failed()) { std::printf("video: dash join failed: %s\n", qPrintable(mux->error)); endDownload(); return; }
                    written(mux->take());
                });
                QObject::connect(t, &QNetworkReply::finished, [this, t, s, mpd] {
                    std::printf("video: track %d done, status %d, %s\n", s, t->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt(),
                                qPrintable(t->errorString()));
                    if (!mux) return;
                    if (t->error() != QNetworkReply::NoError && t->error() != QNetworkReply::OperationCanceledError && got == 0) { fallback(mpd); return; }
                    mux->finish(s);
                    written(mux->take());
                    if (mux->finished()) {
                        file.close();
                        if (!started && got > 0) startPlayer(file.fileName());
                    }
                });
            }
        });
    }
    // no usable DASH: an Invidious instance also serves the progressive 360p MP4 (itag 18)
    void fallback(const QUrl &mpd)
    {
        const QRegularExpressionMatch m = QRegularExpression(QStringLiteral("/api/manifest/dash/id/([\\w-]+)")).match(mpd.toString());
        if (!m.hasMatch()) { std::printf("video: no playable track\n"); return; }
        std::printf("video: DASH not usable, the 360p MP4 instead\n");
        fetch(mpd.resolved(QUrl(QStringLiteral("/latest_version?id=%1&itag=18&local=true").arg(m.captured(1)))));
    }
    void fetch(const QUrl &url)
    {
        if (!openFile()) return;
        QNetworkRequest rq(url);
        rq.setAttribute(QNetworkRequest::FollowRedirectsAttribute, true);
        download = net->get(rq);
        std::printf("video: fetching %s\n", qPrintable(url.toString().left(120)));
        QNetworkReply *r = download;
        QObject::connect(r, &QNetworkReply::readyRead, [this, r] {
            const QByteArray d = r->readAll();
            file.write(d);
            file.flush();
            got += d.size();
            if (got > kMaxBytes) { std::printf("video: over %lld MB, cut\n", kMaxBytes >> 20); r->abort(); return; }
            if (duration <= 0 && got <= kStartBytes + d.size()) {
                QFile head(file.fileName());
                if (head.open(QIODevice::ReadOnly)) duration = mp4Duration(head.read(got));
            }
            if (!started && got >= kStartBytes) startPlayer(file.fileName());
        });
        QObject::connect(r, &QNetworkReply::finished, [this, r] {
            std::printf("video: fetched %lld KB, status %d, %s\n", got >> 10,
                        r->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt(), qPrintable(r->errorString()));
            if (file.isOpen()) file.close();
            if (!started && got > 0) startPlayer(file.fileName());
        });
    }
    void play(const QString &url, double at)
    {
        if (url.isEmpty()) return;                         // a <video> without a source the player can take
        if (url != src) {
            stop();
            src = url;
            startAt = at;
            duration = 0;
            playing = true;
            const bool dash = url.contains(QLatin1String("/api/manifest/dash/")) || url.contains(QLatin1String(".mpd"));
            if (net && dash) fetchDash(QUrl(url));
            else if (url.startsWith(QLatin1String("file:"))) {
                QFile head(QUrl(url).toLocalFile());
                if (head.open(QIODevice::ReadOnly)) duration = mp4Duration(head.read(4 << 20));
                startPlayer(QUrl(url).toLocalFile());
            }
            else if (net) fetch(QUrl(url));
            return;
        }
        if (!playing && started) {
            if (duration > 0 && time() >= duration - 0.2) { base = 0; send("seektotime 0\n"); }
            send("resume\n");
        }
        playing = true;
        clock.start();
    }
    void pause()
    {
        if (!playing) return;
        base += clock.elapsed();
        playing = false;
        if (started) send("pause\n");
    }
    void seek(const QString &url, double at)
    {
        if (url != src) { play(url, at); return; }
        if (!started) { startAt = at; return; }
        base = qint64(at * 1000);
        clock.start();
        send("seektotime " + QByteArray::number(base) + "\n");
    }
    void stop()
    {
        if (src.isEmpty()) return;
        if (started) send("stop\n");
        endDownload();
        started = false;
        src.clear();
        playing = false;
        image = QImage();
        seq = 0;
        rect = QRect();
    }
    // a new frame from the emulator shim (a car has none: Cinemo's own window is on the screen)
    bool poll()
    {
        QFile f(QStringLiteral("/dev/shmem/browser/video.raw"));
        if (src.isEmpty() || !f.open(QIODevice::ReadOnly)) return false;
        const QByteArray head = f.read(64);
        if (head.size() < 64) return false;
        quint32 h[16];
        std::memcpy(h, head.constData(), sizeof h);
        if (h[0] != 0x4d485356 || (h[1] & 1) || h[1] == frameSeq) return false;
        frameSeq = h[1];
        if (!h[8] || h[5] != 9 || h[4] < h[2] * 4) { image = QImage(); return true; }   // hidden, or not RGBX8888
        raw = f.read(h[6]);
        if (raw.size() < int(h[6])) return false;
        f.seek(4);                                         // the shim wrote the next frame meanwhile: a torn picture, wait
        quint32 again = 0;
        if (f.read((char *)&again, 4) != 4 || again != h[1]) { frameSeq = 0; return false; }
        image = QImage((const uchar *)raw.constData(), int(h[2]), int(h[3]), int(h[4]), QImage::Format_RGB32);
        source = QRect(0, 0, h[9] ? int(h[9]) : int(h[2]), h[10] ? int(h[10]) : int(h[3]));
        return true;
    }
};

// Cookies kept in a file: an engine restart (the screen closed, a new build) keeps the logins and a site's bot check.
// Session cookies too, they end when the file goes (it is in RAM: a unit restart clears it).
class Jar : public QNetworkCookieJar {
public:
    explicit Jar(const QString &path) : file(path)
    {
        QFile f(file);
        QList<QNetworkCookie> kept;
        if (f.open(QIODevice::ReadOnly))
            for (const QByteArray &line : f.readAll().split('\n'))
                for (const QNetworkCookie &c : QNetworkCookie::parseCookies(line)) if (c.isSessionCookie() || c.expirationDate() > QDateTime::currentDateTime()) kept << c;
        setAllCookies(kept);
        std::printf("cookies: %d from %s\n", kept.size(), qPrintable(file));
    }
    bool setCookiesFromUrl(const QList<QNetworkCookie> &list, const QUrl &url) override
    {
        const bool r = QNetworkCookieJar::setCookiesFromUrl(list, url);
        if (r) save();
        return r;
    }
private:
    void save()
    {
        QByteArray out;
        for (const QNetworkCookie &c : allCookies()) out += c.toRawForm(QNetworkCookie::Full) + '\n';
        QFile f(file + QStringLiteral(".new"));
        if (f.open(QIODevice::WriteOnly) && f.write(out) == out.size()) { f.close(); QFile::remove(file); f.rename(file); }
    }
    QString file;
};

const char kCmdDir[] = "/dev/shmem/wkscreen";
const char kCmdFile[] = "/dev/shmem/wkscreen/cmd";

}  // namespace

// SIGBUS/SIGSEGV: print where (pc, lr, fault address, and main's address to undo the load offset), then die.
// QNX ARM ucontext: uc_link(4) + uc_sigmask(8) + uc_stack(12), then the 17 gpr registers (pc = 15, lr = 14).
static void crashed(int sig, siginfo_t *si, void *uc)
{
    const unsigned *gpr = (const unsigned *)uc + 6;
    std::fprintf(stdout, "crash sig=%d code=%d pc=%#x lr=%#x here=%p\n", sig, si->si_code,
                 gpr[15], gpr[14], (void *)&crashed);
    // likely return addresses: stack words that point into this binary's code (symbolize with the unstripped one)
    const unsigned *sp = (const unsigned *)gpr[13];
    const unsigned lo = 0x100000, hi = (unsigned)(uintptr_t)&crashed + 0x4000000;
    int shown = 0;
    std::fprintf(stdout, "stack:");
    for (int i = 0; i < 4096 && shown < 48; i++)
        if (sp[i] > lo && sp[i] < hi && (sp[i] & 1 || 1)) { std::fprintf(stdout, " %#x", sp[i]); shown++; }
    std::fprintf(stdout, "\n");
    std::fflush(stdout);
    signal(sig, SIG_DFL);
    raise(sig);
}

static int realMain(int argc, char **argv)
{
    {
        struct sigaction sa;
        std::memset(&sa, 0, sizeof sa);
        sa.sa_sigaction = crashed;
        sa.sa_flags = SA_SIGINFO;
        sigaction(SIGBUS, &sa, nullptr);
        sigaction(SIGSEGV, &sa, nullptr);
    }
    QApplication app(argc, argv);
    // the guest has no locale set: Qt then sends a stray Accept-Language; WK_LANG (default en-US) decides
    QLocale::setDefault(QLocale(QString::fromLatin1(qgetenv("WK_LANG").isEmpty() ? "en_US" : qgetenv("WK_LANG").replace('-', '_'))));
    if (argc < 2) { std::fprintf(stderr, "usage: wkscreen URL [W H]\n"); return 2; }
    setvbuf(stdout, nullptr, _IOLBF, 0);
    const QUrl url = QUrl::fromUserInput(QString::fromLocal8Bit(argv[1]));
    const int w = argc > 3 ? atoi(argv[2]) : 1440, h = argc > 3 ? atoi(argv[3]) : 540;
    const int x = argc > 5 ? atoi(argv[4]) : 0, y = argc > 5 ? atoi(argv[5]) : 0;

    static Screen screen;
    if (!screen.open(w, h, x, y)) return 1;
    QDir().mkpath(kCmdDir);

    QWebSettings *s = QWebSettings::globalSettings();
    s->setAttribute(QWebSettings::JavascriptEnabled, true);
    const QString store = qEnvironmentVariableIsSet("WK_STORE") ? qEnvironmentVariable("WK_STORE") : QStringLiteral("/dev/shmem/wkstore");
    s->setAttribute(QWebSettings::LocalStorageEnabled, true);
    QDir().mkpath(store);
    s->setLocalStoragePath(store);
    s->setOfflineStoragePath(store);

    static Page page;
    const int kBar = h >= 300 ? 64 : 0;          // the toolbar (none on a small test window)
    const int kTop = kBar ? 56 : 0;              // the header over the page
    screen.top = kTop;
    static int barSelected = -1;
    static QString address;
    const QUrl startUrl = url;
    page.setViewportSize(QSize(w, h - kBar - kTop));
    QWebSettings::setObjectCacheCapacities(0, 4 * 1024 * 1024, 8 * 1024 * 1024);
    QWebSettings::setMaximumPagesInCache(0);
    // TLS session resumption fails against some servers (a POST on a new connection: "SSL handshake failed"):
    // every connection makes a full handshake
    {
        QSslConfiguration tls = QSslConfiguration::defaultConfiguration();
        tls.setSslOption(QSsl::SslOptionDisableSessionTickets, true);
        tls.setSslOption(QSsl::SslOptionDisableSessionPersistence, true);
        tls.setSslOption(QSsl::SslOptionDisableSessionSharing, true);
        // the unit has no CA bundle: without one every certificate is "untrusted" and its errors must be ignored per
        // reply, which Qt loses on the extra connections it opens to a host ("SSL handshake failed" on youtube,
        // facebook, reddit...); a Mozilla bundle next to the engine (or $WK_CA) makes those connections clean
        // QNX gives Qt no executable path and argv[0] is a bare name: the bundle sits next to the store directory
        // (the Browser daemon passes WK_STORE=<engine dir>/store)
        const QString ca = qEnvironmentVariableIsSet("WK_CA") ? qEnvironmentVariable("WK_CA")
                                                               : QDir(store).absoluteFilePath("../cacert.pem");
        const QList<QSslCertificate> roots = QSslCertificate::fromPath(ca, QSsl::Pem);
        if (!roots.isEmpty()) tls.setCaCertificates(roots);
        std::printf("tls: %d root certificates from %s\n", int(roots.size()), qPrintable(ca));
        QSslConfiguration::setDefaultConfiguration(tls);
    }
    // no CA bundle and a Jan 01 clock in the guest yet: certificate errors are reported, not fatal (first light)
    QObject::connect(page.networkAccessManager(), &QNetworkAccessManager::sslErrors,
                     [](QNetworkReply *r, const QList<QSslError> &errs) {
                         for (const QSslError &e : errs) std::printf("ssl: %s\n", qPrintable(e.errorString()));
                         r->ignoreSslErrors();
                     });
    // a failed request: which host and why (TLS problems show only here)
    QObject::connect(page.networkAccessManager(), &QNetworkAccessManager::finished, [](QNetworkReply *r) {
        if (r->error() != QNetworkReply::NoError && r->error() != QNetworkReply::OperationCanceledError)
            std::printf("net: %d %s %s\n", int(r->error()), qPrintable(r->url().toString().left(120)),
                        qPrintable(r->errorString()));
    });
    static bool dirty = true, videoDirty = false;
    static Video video;
    static Osk osk;
    osk.setArea(w, h - kBar - kTop);
    osk.setHistoryFile(store + QStringLiteral("/history.txt"));
    screen.keyboard = [](QPainter &p) { osk.draw(p); };
    video.net = page.networkAccessManager();
    video.uptime.start();
    page.networkAccessManager()->setCookieJar(new Jar(store + QStringLiteral("/cookies.txt")));
    QElapsedTimer t; t.start();
    QObject::connect(page.mainFrame(), &QWebFrame::javaScriptWindowObjectCleared, [&] {
        page.mainFrame()->evaluateJavaScript(QString::fromLatin1(kVideoScript));
    });
    QObject::connect(&page, &QWebPage::loadFinished, [&](bool ok) {
        std::printf("loadFinished ok=%d after %lld ms, title=%s\n", ok, (long long)t.elapsed(),
                    qPrintable(page.mainFrame()->title()));
        // App links (tg:, mailto:, ...) have nothing to open them here: back to the page instead of an error page.
        const QByteArray scheme = page.mainFrame()->requestedUrl().scheme().toLatin1();
        if (!ok && scheme != "http" && scheme != "https") {
            std::printf("skip %s link\n", scheme.constData());
            page.triggerAction(QWebPage::Back);
            return;
        }
        dirty = true;
        if (ok) osk.remember(page.mainFrame()->url().toString(), page.mainFrame()->title());
        const QByteArray status = qgetenv("WK_STATUS");
        if (!status.isEmpty()) {
            QFile f(QString::fromLocal8Bit(status));
            if (f.open(QIODevice::WriteOnly | QIODevice::Truncate))
                f.write(page.mainFrame()->url().toEncoded() + "\n" + page.mainFrame()->title().toUtf8() + "\n");
        }
    });
    auto setAddress = [&] {
        const QUrl u = page.mainFrame()->url();
        screen.title = page.mainFrame()->title().isEmpty() ? u.host() : page.mainFrame()->title();
        address = u.host() + (u.path().length() > 1 ? u.path() : QString());
        dirty = true;
    };
    QObject::connect(&page, &QWebPage::loadStarted, [&] {
        video.stop();
        address = QStringLiteral("Loading ") + page.mainFrame()->requestedUrl().host() + QStringLiteral("...");
        dirty = true;
    });
    QObject::connect(page.mainFrame(), &QWebFrame::titleChanged, [&](const QString &) { setAddress(); });
    QObject::connect(page.mainFrame(), &QWebFrame::urlChanged, [&](const QUrl &) { setAddress(); });
    { QFocusEvent in(QEvent::FocusIn); page.event(&in); }   // no view: the page must be told it has the focus
    auto key = [](int code, Qt::KeyboardModifiers mods) {
        QKeyEvent down(QEvent::KeyPress, code, mods), up(QEvent::KeyRelease, code, mods);
        page.event(&down);
        page.event(&up);
    };

    // an address, or words: a search ("bmw.com" -> http://)
    auto openAddress = [&](const QString &typed) {
        const QString text = typed.trimmed();
        QUrl target = QUrl::fromUserInput(text);
        if ((!text.contains('.') && !text.contains(':')) || text.contains(' ')) {
            target = QUrl(QStringLiteral("https://lite.duckduckgo.com/lite/"));
            QUrlQuery q; q.addQueryItem(QStringLiteral("q"), text); target.setQuery(q);
        }
        t.restart();
        page.mainFrame()->load(target);
    };
    osk.type = [](const QString &text) {
        QKeyEvent down(QEvent::KeyPress, 0, Qt::NoModifier, text);
        page.event(&down);
        dirty = true;
    };
    osk.pageKey = [&](int code) { key(code, Qt::NoModifier); dirty = true; };
    osk.go = [&](const QString &text) { openAddress(text); };
    osk.changed = [] { videoDirty = true; };   // the screen again without a new page render
    // the keyboard: "address" (the address line and the history) or "text" (into the focused field, kept in view)
    auto want = [&](const char *what) {
        std::printf("keyboard %s\n", what);
        barSelected = -1;
        if (!std::strcmp(what, "address")) { osk.open(true, page.mainFrame()->url().toString()); return; }
        osk.open(false, QString());
        page.currentFrame()->evaluateJavaScript(QStringLiteral(
            "(function(H){var e=document.activeElement;if(!e||!e.getBoundingClientRect)return;"
            "var r=e.getBoundingClientRect();if(r.bottom>H-10||r.top<0)window.scrollBy(0,r.bottom-H+60);})(%1)")
            .arg(h - kBar - kTop - osk.textHeight()));
        dirty = true;
    };
    // the focused element takes typed text (a text input, a text area, an editable element)
    auto focusIsField = [&] {
        return page.currentFrame()->evaluateJavaScript(QStringLiteral(
            "(function(e){return !!e && (e.isContentEditable || e.tagName=='TEXTAREA' || (e.tagName=='INPUT' && "
            "!/^(button|submit|reset|checkbox|radio|image|file|hidden|range|color)$/i.test(e.type)))})"
            "(document.activeElement)")).toBool();
    };
    // a toolbar button: Back / Reload / Home here, address and keyboard by the plugin's speller
    auto barAction = [&](int i) {
        std::printf("bar %d\n", i);
        if (i == kBarBack) page.triggerAction(QWebPage::Back);
        else if (i == kBarReload) page.triggerAction(QWebPage::Reload);
        else if (i == kBarHome) { t.restart(); page.mainFrame()->load(startUrl); }
        else if (i == kBarAddress) {
            if (osk.shown && osk.address) osk.close();
            else want("address");
        }
        else if (i == kBarKeyboard) {
            if (osk.shown) osk.close();
            else want(focusIsField() ? "text" : "address");
        }
        else if (i == kBarClose) {
            if (osk.shown) osk.close();
            QFile request(QStringLiteral("/dev/shmem/browser/close"));
            request.open(QIODevice::WriteOnly);
            video.pause();
            screen.setVisible(false);              // the HMI at once; the plugin's screen change sends "hide" too
        }
    };
    // repaint at most every 150 ms, only when WebKit asked for it or the page scrolled
    QObject::connect(&page, &QWebPage::repaintRequested, [](const QRect &) { dirty = true; });
    QObject::connect(&page, &QWebPage::scrollRequested, [](int, int, const QRect &) { dirty = true; });
    QTimer frame;
    static int frameTick = 0;
    QObject::connect(&frame, &QTimer::timeout, [&] {
        // the page at most every 150 ms; a video frame as it comes
        static int shownMinute = -1;           // the header's clock: the screen again once a minute
        if (QTime::currentTime().minute() != shownMinute) { shownMinute = QTime::currentTime().minute(); videoDirty = true; }
        const bool pageDue = dirty && (++frameTick % 4 == 0 || video.src.isEmpty());
        if (!pageDue && !videoDirty) return;
        if (pageDue) dirty = false;
        videoDirty = false;
        screen.show(page, pageDue, kBar, barSelected, address, video.image, video.source, video.rect,
                    [](QPainter &p) { video.drawControls(p); });
    });
    frame.start(40);

    // <video>: the page's requests to the player, the clock back to the page, new frames
    QTimer videoTimer;
    static int videoTick = 0;
    QObject::connect(&videoTimer, &QTimer::timeout, [&] {
        if (video.poll()) videoDirty = true;
        if (++videoTick % 5) return;                       // the page every 200 ms
        const QString st = page.mainFrame()->evaluateJavaScript(QStringLiteral("window.__nv ? __nv.state() : ''")).toString();
        if (st.isEmpty()) return;
        const QStringList f = st.split('|');
        if (f.size() < 8) return;
        const QString url = f.mid(7).join('|');
        const int seq = f[0].toInt();
        if (seq != video.seq) {
            video.seq = seq;
            std::printf("video %s %s at %s\n", qPrintable(f[1]), qPrintable(url.left(100)), qPrintable(f[2]));
            if (f[1] == QLatin1String("play")) video.play(url, f[2].toDouble());
            else if (f[1] == QLatin1String("pause")) video.pause();
            else if (f[1] == QLatin1String("seek")) video.seek(url, f[2].toDouble());
            videoDirty = true;
        }
        const QRect r(f[3].toInt(), f[4].toInt(), f[5].toInt(), f[6].toInt());
        if (r != video.rect) { video.rect = r; videoDirty = true; }
        if (!video.src.isEmpty()) {
            const bool wasPlaying = video.playing;
            video.checkEnd();
            if (wasPlaying != video.playing || video.controlsShown()) videoDirty = true;   // the controls' clock and bar
            page.mainFrame()->evaluateJavaScript(QStringLiteral("__nv.tick(%1, %2, %3)").arg(video.time(), 0, 'f', 2)
                                                 .arg(video.playing ? QStringLiteral("true") : QStringLiteral("false"))
                                                 .arg(video.duration, 0, 'f', 2));
        }
    });
    videoTimer.start(40);

    QTimer commands;
    QObject::connect(&commands, &QTimer::timeout, [&] {
        QFile f(kCmdFile);
        if (!f.open(QIODevice::ReadOnly)) return;
        const QList<QByteArray> lines = f.readAll().split('\n');
        f.close();
        f.remove();
        for (const QByteArray &raw : lines) {
            const QByteArray line = raw.trimmed();
            if (line.isEmpty()) continue;
            std::printf("cmd %s\n", line.constData());
            QWebFrame *mf = page.mainFrame();
            if (line.startsWith("dy ")) mf->scroll(0, line.mid(3).toInt() * 60);
            else if (line.startsWith("scroll ")) {     // a touch drag: pixels
                const QList<QByteArray> d = line.mid(7).split(' ');
                if (d.size() == 2) mf->scroll(d[0].toInt(), d[1].toInt());
            }
            else if (line.startsWith("dx ")) mf->scroll(line.mid(3).toInt() * 60, 0);
            else if (line.startsWith("clock ")) {
                g_clockOffset = line.mid(6).trimmed().toLongLong() - QDateTime::currentSecsSinceEpoch();
                g_haveClock = true; videoDirty = true;
            }
            else if (line.startsWith("url ")) openAddress(QString::fromUtf8(line.mid(4)));
            else if (line.startsWith("get")) {   // diagnostics: "get|get2 URL", a request via the page's stack (HTTP/2)
                const QUrl u(QString::fromUtf8(line.mid(line.indexOf(' ') + 1)).trimmed());
                QNetworkRequest rq(u);
                if (line.startsWith("get2 ")) rq.setAttribute(QNetworkRequest::HTTP2AllowedAttribute, true);
                QNetworkReply *r = page.networkAccessManager()->get(rq);
                QObject::connect(r, &QNetworkReply::encrypted, [r]() {
                    std::printf("get %s: encrypted\n", qPrintable(r->url().toString()));
                });
                QObject::connect(r, &QNetworkReply::finished, [r]() {
                    std::printf("get %s: status %d error %d %s location %s\n", qPrintable(r->url().toString()),
                                r->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt(), int(r->error()),
                                qPrintable(r->errorString()), r->rawHeader("Location").constData());
                    r->deleteLater();
                });
            }
            else if (line.startsWith("tls")) {   // diagnostics: "tls|tls6|tlsa HOST", a TLS handshake (IPv6; ALPN)
                QSslSocket *sock = new QSslSocket;
                const bool v6 = line.startsWith("tls6 "), alpn = line.startsWith("tlsa ");
                const QString host = QString::fromUtf8(line.mid(line.indexOf(' ') + 1)).trimmed();
                if (alpn) {
                    QSslConfiguration c = sock->sslConfiguration();
                    c.setAllowedNextProtocols({QByteArray("http/1.1")});
                    sock->setSslConfiguration(c);
                }
                QObject::connect(sock, QOverload<const QList<QSslError> &>::of(&QSslSocket::sslErrors),
                                 [sock](const QList<QSslError> &) { sock->ignoreSslErrors(); });
                QObject::connect(sock, &QSslSocket::encrypted, [sock, host]() {
                    std::printf("tls %s: ok %s %s\n", qPrintable(host),
                                sock->sessionProtocol() == QSsl::TlsV1_3 ? "TLS1.3" : "TLS<=1.2",
                                qPrintable(sock->sessionCipher().name()));
                    sock->deleteLater();
                });
                QObject::connect(sock, &QAbstractSocket::errorOccurred,
                                 [sock, host](QAbstractSocket::SocketError e) {
                    std::printf("tls %s: error %d %s\n", qPrintable(host), int(e), qPrintable(sock->errorString()));
                    sock->deleteLater();
                });
                sock->connectToHostEncrypted(host, 443, QIODevice::ReadWrite,
                                             v6 ? QAbstractSocket::IPv6Protocol : QAbstractSocket::IPv4Protocol);
            }
            else if (line.startsWith("focus ")) {
                const int n = line.mid(6).toInt();
                for (int i = 0; i < qAbs(n) && i < 20; i++)
                    key(n > 0 ? Qt::Key_Tab : Qt::Key_Backtab, n > 0 ? Qt::NoModifier : Qt::ShiftModifier);
            }
            else if (line == "click") {                 // the knob press: a field opens the keyboard, else Enter
                if (focusIsField()) want("text");
                else key(Qt::Key_Return, Qt::NoModifier);
            }
            else if (line.startsWith("text ") && osk.shown && osk.address) osk.typed(QString::fromUtf8(line.mid(5)));
            else if (line.startsWith("key ") && osk.shown && osk.address) osk.named(QString::fromUtf8(line.mid(4)));
            else if (line.startsWith("text ")) {
                // into the focused field, as if typed (the page's own input events fire)
                QKeyEvent down(QEvent::KeyPress, 0, Qt::NoModifier, QString::fromUtf8(line.mid(5)));
                page.event(&down);
            }
            else if (line.startsWith("cursor ")) {
                const QList<QByteArray> xy = line.mid(7).split(' ');
                if (xy.size() == 2) {
                    screen.cursor = QPoint(qBound(0, xy[0].toInt(), w - 1), qBound(0, xy[1].toInt(), h - 1));
                    if (screen.cursor.y() >= kTop && screen.cursor.y() < h - kBar) {
                        QMouseEvent move(QEvent::MouseMove, QPointF(screen.cursor - QPoint(0, kTop)), Qt::NoButton,
                                         Qt::NoButton,
                                         Qt::NoModifier);
                        page.event(&move);
                    }
                } else {
                    screen.cursor = QPoint(-1, -1);
                }
                videoDirty = true;   // the arrow alone: the screen again without a new page render
                continue;
            }
            else if (line.startsWith("tap ")) {
                // a touch (the emulator's web UI, the car's touch screen later): press + release at window pixels
                const QList<QByteArray> xy = line.mid(4).split(' ');
                if (xy.size() == 2) {
                    const QPointF tapped(xy[0].toInt(), xy[1].toInt()), at = tapped - QPointF(0, kTop);  // page
                    if (kTop && tapped.y() < kTop) {        // the header: its house closes, like the toolbar's Close
                        if (tapped.x() < 2 * kTop) barAction(kBarClose);
                        continue;
                    }
                    if (osk.tap(at.toPoint())) continue;
                    if (kBar && tapped.y() >= h - kBar) {
                        for (int i = 0; i < kBarCount; i++)
                            if (barButton(i, w, h - kBar, kBar).contains(tapped.toPoint())) barAction(i);
                        dirty = true;
                        continue;
                    }
                    if (video.touch(at.toPoint())) { videoDirty = true; continue; }
                    QMouseEvent down(QEvent::MouseButtonPress, at, Qt::LeftButton, Qt::LeftButton, Qt::NoModifier);
                    QMouseEvent up(QEvent::MouseButtonRelease, at, Qt::LeftButton, Qt::NoButton, Qt::NoModifier);
                    page.event(&down); page.event(&up);
                    if (page.mainFrame()->hitTestContent(at.toPoint()).isContentEditable() || focusIsField()) want("text");
                    else osk.close();
                }
            }
            else if (line.startsWith("key ")) {
                // named keys (a laptop keyboard in the emulator, an on-screen keyboard later)
                static const struct { const char *name; int code; const char *text; } keys[] = {
                    {"backspace", Qt::Key_Backspace, ""}, {"delete", Qt::Key_Delete, ""}, {"left", Qt::Key_Left, ""},
                    {"right", Qt::Key_Right, ""}, {"up", Qt::Key_Up, ""}, {"down", Qt::Key_Down, ""},
                    {"home", Qt::Key_Home, ""}, {"end", Qt::Key_End, ""}, {"escape", Qt::Key_Escape, ""},
                    {"space", Qt::Key_Space, " "}, {"enter", Qt::Key_Return, "\r"},
                };
                const QByteArray name = line.mid(4);
                for (const auto &k : keys)
                    if (name == k.name) {
                        QKeyEvent down(QEvent::KeyPress, k.code, Qt::NoModifier, QString::fromLatin1(k.text));
                        QKeyEvent up(QEvent::KeyRelease, k.code, Qt::NoModifier, QString::fromLatin1(k.text));
                        page.event(&down); page.event(&up);
                    }
            }
            else if (line.startsWith("ring ")) {
                // the controller: one ring over the page's links and fields, then the toolbar buttons
                const QByteArray arg = line.mid(5);
                if (osk.shown) { if (arg == "press") osk.press(); else osk.ring(arg.toInt()); continue; }
                if (arg == "press") {
                    if (barSelected >= 0) barAction(barSelected);
                    else if (focusIsField()) want("text");
                    else key(Qt::Key_Return, Qt::NoModifier);
                } else {
                    const int n = arg.toInt();
                    for (int i = 0; i < qAbs(n) && i < 20; i++) {
                        const bool next = n > 0;
                        if (barSelected >= 0) {
                            barSelected += next ? 1 : -1;
                            if (barSelected < 0 || barSelected >= kBarCount) {   // off the bar: back into the page
                                barSelected = -1;
                                if (!page.focusNextPrevChild(next)) barSelected = next ? 0 : kBarCount - 1;
                            }
                        } else if (!page.focusNextPrevChild(next)) {
                            barSelected = next ? 0 : kBarCount - 1;              // past the last link: the toolbar
                        }
                    }
                    std::printf("ring %d -> bar %d\n", n, barSelected);
                }
                dirty = true;
            }
            else if (line.startsWith("bar ")) {
                const QByteArray arg = line.mid(4);
                if (arg == "press") { if (barSelected >= 0) barAction(barSelected); }
                else barSelected = qBound(-1, arg.toInt(), kBarCount - 1);
            }
            else if (line == "hide") { video.pause(); screen.setVisible(false); }
            else if (line == "show") screen.setVisible(true);
            else if (line == "back") page.triggerAction(QWebPage::Back);
            else if (line == "reload") page.triggerAction(QWebPage::Reload);
            else if (line == "quit") { video.stop(); std::fflush(stdout); _exit(0); }   // skip static teardown (known exit crash)
            dirty = true;
        }
    });
    commands.start(100);

    page.mainFrame()->load(url);
    return app.exec();
}

// Heavy pages (big scripts, deep layout) need far more stack than QNX gives the main thread: everything, Qt's
// "main thread" included (the one that makes the QApplication), runs on a thread with a big stack.
namespace {
struct Args { int argc; char **argv; int ret; };
void *runMain(void *p) { Args *a = (Args *)p; a->ret = realMain(a->argc, a->argv); return nullptr; }
}

int main(int argc, char **argv)
{
    // JavaScriptCore's parallel GC helpers corrupt the heap on QNX 6.5 (youtube.com, t.me: SIGBUS/SIGSEGV in libc's
    // free lists under Heap::copyBackingStores): collect on one thread.
    setenv("JSC_numberOfGCMarkers", "1", 0);
    // a page too big for the unit (youtube.com) must end this process, not starve the whole system
    const char *mb = std::getenv("WK_MEMORY_MB");
    struct rlimit lim;
    lim.rlim_cur = lim.rlim_max = (rlim_t)(mb && *mb ? atoi(mb) : 360) * 1024 * 1024;
    if (setrlimit(RLIMIT_AS, &lim) != 0) std::printf("setrlimit failed\n");
    Args a = { argc, argv, 1 };
    pthread_attr_t attr;
    pthread_t t;
    pthread_attr_init(&attr);
    pthread_attr_setstacksize(&attr, 8 * 1024 * 1024);
    if (pthread_create(&t, &attr, runMain, &a) != 0)
        return realMain(argc, argv);
    pthread_join(t, nullptr);
    return a.ret;
}
