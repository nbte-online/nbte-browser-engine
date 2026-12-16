// osk.h - the browser's own on-screen keyboard, drawn by the engine over the page (no HMI speller: the page stays
// in view while you type). Two modes:
//   text    - keys at the bottom of the page area; every key goes straight into the focused field of the page.
//   address - the whole page area: an edit line on top, up to kSuggestions entries of the history under it (recent
//             first, filtered by what is typed), keys below. Go (or a history entry) loads the address.
// Input: tap(point) for a touch or a track pad tap, ring(n) / press() for the controller (selection walks the
// history entries, then the keys), typed(text) / named(key) for a real keyboard (the emulator's web UI).
// Layers: Latin, Ukrainian, symbols; Shift is one-shot. History: "URL\tTITLE" lines in a file, newest first.
#pragma once
#include <QFile>
#include <QPainter>
#include <QRect>
#include <QString>
#include <QStringList>
#include <QVector>
#include <functional>

class Osk {
public:
    enum Action { Char, Shift, Layer, Symbols, Backspace, Space, Enter, Hide };
    struct Key { QString label; Action action; double units; };
    struct Item { QRect rect; int suggestion; Key key; };   // suggestion >= 0: a history entry, else a key

    std::function<void(const QString &)> type;   // text into the page's focused field
    std::function<void(int)> pageKey;            // a Qt key code into the page (Backspace, Return)
    std::function<void(const QString &)> go;     // the address line's Go
    std::function<void()> changed;               // repaint

    bool shown = false, address = false;

    void setHistoryFile(const QString &path) { historyPath = path; loadHistory(); }
    void setArea(int width, int pageHeight) { w = width; pageH = pageHeight; }

    // the height the keyboard covers at the bottom of the page area (text mode), for scrolling the field into view
    int textHeight() const { return kRows * kKeyH + 2 * kPad; }

    void open(bool addressMode, const QString &current)
    {
        shown = true; address = addressMode;
        edit = addressMode ? current : QString();
        fresh = addressMode;
        layer = 0; shift = false;
        layout();
        selected = firstLetter();
        if (address && suggestions > 0) selected = 0;
        changed();
    }
    void close() { if (!shown) return; shown = false; changed(); }

    // a touch at window pixels: true when it landed on the keyboard (even between keys)
    bool tap(const QPoint &at)
    {
        if (!shown || !area().contains(at)) return false;
        for (int i = 0; i < items.size(); i++)
            if (items[i].rect.contains(at)) { selected = i; activate(items[i]); break; }
        return true;
    }
    void ring(int n)
    {
        if (!shown || items.isEmpty()) return;
        selected = qBound(0, (selected < 0 ? 0 : selected) + n, items.size() - 1);
        changed();
    }
    void press() { if (shown && selected >= 0 && selected < items.size()) activate(items[selected]); }

    // a real keyboard: in address mode the edit line takes it, in text mode the page does (the caller)
    void typed(const QString &text) { if (address) { insert(text); } }
    void named(const QString &name)
    {
        if (!address) return;
        if (name == QLatin1String("backspace")) backspace();
        else if (name == QLatin1String("enter")) submit();
        else if (name == QLatin1String("escape")) close();
        else if (name == QLatin1String("space")) insert(QStringLiteral(" "));
    }

    void remember(const QString &url, const QString &title)
    {
        if (url.isEmpty() || !(url.startsWith(QLatin1String("http://")) || url.startsWith(QLatin1String("https://"))))
            return;
        for (int i = history.size() - 1; i >= 0; i--)
            if (history[i].first == url) history.removeAt(i);
        history.prepend(qMakePair(url, title));
        while (history.size() > kHistoryMax) history.removeLast();
        saveHistory();
    }

    QRect area() const
    {
        return address ? QRect(0, 0, w, pageH) : QRect(0, pageH - textHeight(), w, textHeight());
    }

    void draw(QPainter &p) const
    {
        if (!shown) return;
        p.save();
        p.setRenderHint(QPainter::Antialiasing, true);
        p.fillRect(area(), QColor(0x14, 0x17, 0x1b));
        QFont f = p.font();
        if (address) {
            const QRect line(kPad, kPad, w - 2 * kPad, kLineH);
            p.setPen(QPen(QColor(0x7d, 0xb4, 0xff), 2));
            p.setBrush(QColor(0x2d, 0x33, 0x3b));
            p.drawRoundedRect(line, 8, 8);
            f.setPixelSize(26);
            p.setFont(f);
            const QRect t = line.adjusted(16, 0, -16, 0);
            const QString shownText = edit.isEmpty() ? QStringLiteral("Type an address or words to search") : edit;
            p.setPen(edit.isEmpty() ? QColor(0x8b, 0x94, 0x9e) : QColor(0xe6, 0xed, 0xf3));
            if (fresh && !edit.isEmpty()) {          // all of it is replaced by the first key: shown selected
                const int tw = qMin(p.fontMetrics().horizontalAdvance(edit), t.width());
                p.fillRect(QRect(t.left() - 2, t.top() + 10, tw + 4, t.height() - 20), QColor(0x2f, 0x5f, 0xb3));
            }
            p.drawText(t, Qt::AlignVCenter | Qt::AlignLeft,
                       p.fontMetrics().elidedText(shownText, Qt::ElideLeft, t.width()));
            if (!fresh) {                            // the caret at the end
                const int cx = t.left() + qMin(p.fontMetrics().horizontalAdvance(edit), t.width()) + 2;
                p.fillRect(QRect(cx, t.top() + 12, 2, t.height() - 24), QColor(0xe6, 0xed, 0xf3));
            }
        }
        for (int i = 0; i < items.size(); i++) drawItem(p, items[i], i == selected);
        p.restore();
    }

    void layout()
    {
        items.clear();
        suggestions = 0;
        if (address) {
            const QVector<int> list = matches();
            for (int i = 0; i < list.size(); i++) {
                Item it;
                it.rect = QRect(kPad, kPad + kLineH + 6 + i * kSuggestH, w - 2 * kPad, kSuggestH - 4);
                it.suggestion = list[i];
                items.append(it);
            }
            suggestions = list.size();
        }
        const QVector<QVector<Key>> rows = keyRows();
        const int unit = (w - 2 * kPad) / 12;
        const int top = pageH - kPad - kRows * kKeyH;
        for (int r = 0; r < rows.size(); r++) {
            double units = 0;
            for (const Key &k : rows[r]) units += k.units;
            double x = (w - units * unit) / 2;
            for (const Key &k : rows[r]) {
                Item it;
                it.rect = QRect(int(x) + 3, top + r * kKeyH + 3, int(k.units * unit) - 6, kKeyH - 6);
                it.suggestion = -1;
                it.key = k;
                items.append(it);
                x += k.units * unit;
            }
        }
        if (selected >= items.size()) selected = items.size() - 1;
    }

private:
    static const int kRows = 5, kKeyH = 50, kPad = 8, kLineH = 56, kSuggestH = 44, kSuggestions = 3;
    static const int kHistoryMax = 60;

    int w = 1440, pageH = 476;
    QVector<Item> items;
    int selected = -1, suggestions = 0, layer = 0;   // layer: 0 Latin, 1 Ukrainian, 2 symbols
    bool shift = false, fresh = false;
    QString edit, historyPath;
    QList<QPair<QString, QString>> history;

    static QVector<Key> chars(const QString &s)
    {
        QVector<Key> row;
        for (const QChar c : s) row.append(Key{QString(c), Char, 1});
        return row;
    }
    QVector<QVector<Key>> keyRows() const
    {
        static const char *const latin[] = {"1234567890", "qwertyuiop", "asdfghjkl", "zxcvbnm"};
        static const char *const symbols[] = {"1234567890", "@#$%&*-+()", "/\\:;'\"!?_=", "<>[]{}~|"};
        const QString ukr[] = {QStringLiteral("1234567890"), QString::fromUtf8("йцукенгшщзхї"),
                               QString::fromUtf8("фівапролджє"), QString::fromUtf8("ячсмитьбю")};
        QVector<QVector<Key>> rows;
        for (int r = 0; r < 4; r++) {
            QString s = layer == 1 ? ukr[r] : QString::fromLatin1(layer == 2 ? symbols[r] : latin[r]);
            if (shift && layer != 2) s = s.toUpper();
            QVector<Key> row = chars(s);
            if (r == 3) {
                row.prepend(layer == 2 ? Key{QStringLiteral("ABC"), Symbols, 1.5} : Key{QStringLiteral("Shift"), Shift, 1.5});
                row.append(Key{QStringLiteral("Delete"), Backspace, 1.5});
            }
            rows.append(row);
        }
        QVector<Key> bottom;
        bottom.append(Key{layer == 2 ? QStringLiteral("ABC") : QStringLiteral("?123"), Symbols, 1.5});
        bottom.append(Key{layer == 1 ? QStringLiteral("EN") : QStringLiteral("UA"), Layer, 1});
        bottom.append(Key{address ? QStringLiteral("/") : QStringLiteral(","), Char, 1});
        bottom.append(Key{QStringLiteral(" "), Space, 4});
        bottom.append(Key{address ? QStringLiteral(".com") : QStringLiteral("."), Char, address ? 1.5 : 1});
        bottom.append(Key{address ? QStringLiteral("Go") : QStringLiteral("Enter"), Enter, 1.5});
        bottom.append(Key{QStringLiteral("Hide"), Hide, 1.5});
        rows.append(bottom);
        return rows;
    }
    int firstLetter() const
    {
        for (int i = 0; i < items.size(); i++)
            if (items[i].suggestion < 0 && items[i].key.action == Char && items[i].key.label[0].isLetter()) return i;
        return items.isEmpty() ? -1 : 0;
    }
    QVector<int> matches() const
    {
        QVector<int> out;
        const QString want = fresh ? QString() : edit.trimmed();
        for (int i = 0; i < history.size() && out.size() < kSuggestions; i++)
            if (want.isEmpty() || history[i].first.contains(want, Qt::CaseInsensitive)
                || history[i].second.contains(want, Qt::CaseInsensitive))
                out.append(i);
        return out;
    }

    void drawItem(QPainter &p, const Item &it, bool on) const
    {
        QFont f = p.font();
        p.setPen(on ? QPen(QColor(0x7d, 0xb4, 0xff), 3) : Qt::NoPen);
        if (it.suggestion >= 0) {
            p.setBrush(on ? QColor(0x2f, 0x5f, 0xb3) : QColor(0x1f, 0x24, 0x2a));
            p.drawRoundedRect(it.rect, 6, 6);
            const QPair<QString, QString> &h = history[it.suggestion];
            const QRect t = it.rect.adjusted(16, 0, -16, 0);
            f.setPixelSize(20);
            p.setFont(f);
            p.setPen(QColor(0xe6, 0xed, 0xf3));
            const QString title = h.second.isEmpty() ? h.first : h.second;
            const int half = t.width() / 2;
            p.drawText(QRect(t.left(), t.top(), half - 12, t.height()), Qt::AlignVCenter | Qt::AlignLeft,
                       p.fontMetrics().elidedText(title, Qt::ElideRight, half - 12));
            p.setPen(QColor(0x8b, 0x94, 0x9e));
            p.drawText(QRect(t.left() + half, t.top(), t.width() - half, t.height()), Qt::AlignVCenter | Qt::AlignLeft,
                       p.fontMetrics().elidedText(h.first, Qt::ElideMiddle, t.width() - half));
            return;
        }
        const bool special = it.key.action != Char && it.key.action != Space;
        const bool lit = (it.key.action == Shift && shift) || (it.key.action == Layer && layer == 1);
        p.setBrush(on ? QColor(0x2f, 0x5f, 0xb3) : lit ? QColor(0x3d, 0x55, 0x7a)
                      : special ? QColor(0x24, 0x29, 0x30) : QColor(0x3a, 0x41, 0x4a));
        p.drawRoundedRect(it.rect, 7, 7);
        f.setPixelSize(it.key.label.size() > 1 ? 20 : 26);
        p.setFont(f);
        p.setPen(QColor(0xe6, 0xed, 0xf3));
        p.drawText(it.rect, Qt::AlignCenter, it.key.action == Space ? QStringLiteral("space") : it.key.label);
    }

    void activate(const Item &it)
    {
        if (it.suggestion >= 0) { const QString url = history[it.suggestion].first; close(); go(url); return; }
        switch (it.key.action) {
        case Char: insert(it.key.label); if (shift) { shift = false; relayout(); } break;
        case Space: insert(QStringLiteral(" ")); break;
        case Backspace: backspace(); break;
        case Shift: shift = !shift; relayout(); break;
        case Layer: layer = layer == 1 ? 0 : 1; shift = false; relayout(); break;
        case Symbols: layer = layer == 2 ? 0 : 2; shift = false; relayout(); break;
        case Enter: submit(); break;
        case Hide: close(); break;
        }
        changed();
    }
    void relayout() { layout(); changed(); }
    void insert(const QString &text)
    {
        if (!address) { type(text); return; }
        if (fresh) { edit.clear(); fresh = false; }
        edit += text;
        relayout();
    }
    void backspace()
    {
        if (!address) { pageKey(Qt::Key_Backspace); return; }
        if (fresh) edit.clear(); else edit.chop(1);
        fresh = false;
        relayout();
    }
    void submit()
    {
        if (!address) { pageKey(Qt::Key_Return); close(); return; }
        const QString text = edit.trimmed();
        close();
        if (!text.isEmpty()) go(text);
    }

    void loadHistory()
    {
        history.clear();
        QFile f(historyPath);
        if (!f.open(QIODevice::ReadOnly)) return;
        for (const QByteArray &line : f.readAll().split('\n')) {
            const int tab = line.indexOf('\t');
            if (tab > 0) history.append(qMakePair(QString::fromUtf8(line.left(tab)), QString::fromUtf8(line.mid(tab + 1))));
        }
    }
    void saveHistory() const
    {
        QFile f(historyPath);
        if (historyPath.isEmpty() || !f.open(QIODevice::WriteOnly | QIODevice::Truncate)) return;
        for (const auto &h : history) {
            QString title = h.second;
            title.replace('\n', ' ').replace('\t', ' ');
            f.write(h.first.toUtf8() + '\t' + title.toUtf8() + '\n');
        }
    }
};
