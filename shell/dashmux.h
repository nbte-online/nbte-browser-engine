// dashmux.h - two fragmented MP4 streams (a DASH video track and audio track, each one file of moof+mdat pairs)
// joined on the fly into one fragmented MP4 with two tracks, for a player that takes a file but not a manifest.
// Feed bytes as they arrive (push), take the output (take). Fragments go out in time order, the audio track gets
// a new track_ID. Offsets inside a fragment stay valid: trun data offsets count from the moof, which keeps its mdat.
#pragma once
#include <QByteArray>
#include <QList>
#include <QString>
#include <cstring>

class DashMux {
public:
    // stream 0: video, 1: audio
    void push(int s, const QByteArray &d) { in[s].buf += d; parse(s); flush(); }
    void finish(int s) { in[s].done = true; flush(); }
    bool failed() const { return !error.isEmpty(); }
    QString error;
    QByteArray take() { QByteArray o = out; out.clear(); return o; }
    bool finished() const { return in[0].done && in[1].done && in[0].frags.isEmpty() && in[1].frags.isEmpty(); }

private:
    struct Frag { double t; QByteArray data; };
    struct In {
        QByteArray buf, ftyp, moov, moof;
        QList<Frag> frags;
        quint32 timescale = 0, trackId = 0;
        bool done = false;
    } in[2];
    QByteArray out;
    bool headerOut = false;
    quint32 seq = 0, audioId = 2;

    static quint32 be32(const char *p) { const uchar *q = (const uchar *)p; return quint32(q[0]) << 24 | quint32(q[1]) << 16 | quint32(q[2]) << 8 | q[3]; }
    static quint64 be64(const char *p) { return quint64(be32(p)) << 32 | be32(p + 4); }
    static void put32(char *p, quint32 v) { p[0] = char(v >> 24); p[1] = char(v >> 16); p[2] = char(v >> 8); p[3] = char(v); }
    static QByteArray box(const char *type, const QByteArray &payload)
    {
        QByteArray b(8, 0);
        put32(b.data(), quint32(payload.size() + 8));
        std::memcpy(b.data() + 4, type, 4);
        return b + payload;
    }
    // the child boxes of a container's payload: offset (from the payload start) of the box with that type, or -1
    static int child(const QByteArray &c, int from, int to, const char *type, int *size = nullptr)
    {
        for (int i = from; i + 8 <= to;) {
            quint32 n = be32(c.constData() + i);
            if (n < 8 || i + int(n) > to) return -1;
            if (!std::memcmp(c.constData() + i + 4, type, 4)) { if (size) *size = int(n); return i; }
            i += int(n);
        }
        return -1;
    }

    void parse(int s)
    {
        In &x = in[s];
        int pos = 0;
        while (x.buf.size() - pos >= 8) {
            quint64 n = be32(x.buf.constData() + pos);
            if (n == 1) { if (x.buf.size() - pos < 16) break; n = be64(x.buf.constData() + pos + 8); }
            if (n < 8 || n > (256u << 20)) { error = "bad box"; return; }
            if (quint64(x.buf.size() - pos) < n) break;
            const QByteArray b = x.buf.mid(pos, int(n));
            pos += int(n);
            const char *t = b.constData() + 4;
            if (!std::memcmp(t, "ftyp", 4)) x.ftyp = b;
            else if (!std::memcmp(t, "moov", 4)) { x.moov = b; readMoov(x); }
            else if (!std::memcmp(t, "moof", 4)) x.moof = b;
            else if (!std::memcmp(t, "mdat", 4) && !x.moof.isEmpty()) {
                x.frags << Frag{ fragTime(x), x.moof + b };
                x.moof.clear();
            }
            // sidx, styp, emsg, free: not needed
        }
        x.buf.remove(0, pos);
    }
    void readMoov(In &x)
    {
        const QByteArray &m = x.moov;
        int ts, tn, mi, mn, hi, hn;
        if ((ts = child(m, 8, m.size(), "trak", &tn)) < 0) { error = "no trak"; return; }
        int kh, khn;
        if ((kh = child(m, ts + 8, ts + tn, "tkhd", &khn)) >= 0) x.trackId = be32(m.constData() + kh + 8 + (m[kh + 8] == 1 ? 20 : 12));
        if ((mi = child(m, ts + 8, ts + tn, "mdia", &mn)) >= 0 && (hi = child(m, mi + 8, mi + mn, "mdhd", &hn)) >= 0)
            x.timescale = be32(m.constData() + hi + 8 + (m[hi + 8] == 1 ? 20 : 12));
    }
    double fragTime(const In &x) const
    {
        const QByteArray &f = x.moof;
        int tr, tn, dt, dn;
        if ((tr = child(f, 8, f.size(), "traf", &tn)) < 0 || (dt = child(f, tr + 8, tr + tn, "tfdt", &dn)) < 0 || !x.timescale) return 0;
        const char *p = f.constData() + dt + 8;
        const quint64 v = p[0] == 1 ? be64(p + 4) : be32(p + 4);
        return double(v) / x.timescale;
    }
    // one moov: the video's mvhd and trak, the audio's trak with a new track_ID, both trex
    void header()
    {
        const QByteArray &v = in[0].moov, &a = in[1].moov;
        audioId = in[0].trackId == 2 ? 3 : 2;
        QByteArray payload, mvex;
        int i, n;
        if ((i = child(v, 8, v.size(), "mvhd", &n)) >= 0) { QByteArray h = v.mid(i, n); put32(h.data() + n - 4, audioId + 1); payload += h; }
        for (int k = 8; (i = child(v, k, v.size(), "trak", &n)) >= 0; k = i + n) payload += v.mid(i, n);
        if ((i = child(a, 8, a.size(), "trak", &n)) >= 0) {
            QByteArray t = a.mid(i, n);
            int kh, khn;
            if ((kh = child(t, 8, t.size(), "tkhd", &khn)) >= 0) put32(t.data() + kh + 8 + (t.at(kh + 8) == 1 ? 20 : 12), audioId);
            payload += t;
        }
        for (int s = 0; s < 2; s++) {
            const QByteArray &m = in[s].moov;
            int x, xn;
            if ((x = child(m, 8, m.size(), "mvex", &xn)) < 0) continue;
            for (int k = x + 8; (i = child(m, k, x + xn, "trex", &n)) >= 0; k = i + n) {
                QByteArray t = m.mid(i, n);
                if (s == 1) put32(t.data() + 12, audioId);
                mvex += t;
            }
        }
        payload += box("mvex", mvex);
        out += (in[0].ftyp.isEmpty() ? box("ftyp", QByteArray("iso5\0\0\0\0iso5dash", 16)) : in[0].ftyp) + box("moov", payload);
        headerOut = true;
    }
    void write(int s)
    {
        Frag f = in[s].frags.takeFirst();
        QByteArray &d = f.data;
        int mf, mn, tr, tn, th, thn;
        if ((mf = child(d, 8, be32(d.constData()), "mfhd", &mn)) >= 0) put32(d.data() + mf + 12, ++seq);
        if (s == 1) {
            for (int k = 8; (tr = child(d, k, be32(d.constData()), "traf", &tn)) >= 0; k = tr + tn)
                if ((th = child(d, tr + 8, tr + tn, "tfhd", &thn)) >= 0) put32(d.data() + th + 12, audioId);
        }
        out += d;
    }
    void flush()
    {
        if (failed()) return;
        if (!headerOut) {
            if (in[0].moov.isEmpty() || in[1].moov.isEmpty()) return;
            header();
        }
        for (;;) {
            const bool v = !in[0].frags.isEmpty(), a = !in[1].frags.isEmpty();
            if (v && a) write(in[0].frags.first().t <= in[1].frags.first().t ? 0 : 1);
            else if (v && in[1].done) write(0);
            else if (a && in[0].done) write(1);
            else break;
        }
    }
};
