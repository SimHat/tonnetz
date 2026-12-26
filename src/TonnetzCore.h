// SPDX-License-Identifier: GPL-3.0-or-later
// Pure C++ (no JUCE) Tonnetz logic: lattice geometry, pitch mapping, chord naming and the
// "trace trajectory" bookkeeping. Ported from the behaviour of https://thetonnetz.com/
//
// Conventions (identical to the website):
//   * A node is an integer lattice coordinate (x, y).
//   * Pitch-class id 0 is A, 1 is A#, 2 is B, 3 is C ... 11 is G#  (id = (midi + 3) % 12).
//   * A Tonnetz is described by an interval triple (a, b, c) with a + b + c = 12:
//       noteId(x, y)   = (-x*a + y*c) mod 12
//       rawPitch(x, y) = 81 - x*a + y*(c - 12)
#pragma once

#include <algorithm>
#include <array>
#include <bitset>
#include <cmath>
#include <cstdlib>
#include <functional>
#include <numeric>
#include <optional>
#include <set>
#include <string>
#include <vector>

namespace tn
{
constexpr double xstep = 0.86602540378443864676; // horizontal / vertical spacing ratio
constexpr double baseSize = 50.0;                // svg units for one vertical step

inline int mod (int v, int p) { return ((v % p) + p) % p; }

struct Node
{
    int x = 0, y = 0;
    bool operator== (const Node& o) const { return x == o.x && y == o.y; }
    bool operator!= (const Node& o) const { return ! (*this == o); }
};

using Intervals = std::array<int, 3>;

inline const std::array<Intervals, 12>& tonnetze()
{
    static const std::array<Intervals, 12> t { { { 1, 1, 10 }, { 1, 2, 9 }, { 1, 3, 8 }, { 1, 4, 7 },
                                                 { 1, 5, 6 },  { 2, 2, 8 }, { 2, 3, 7 }, { 2, 4, 6 },
                                                 { 2, 5, 5 },  { 3, 4, 5 }, { 3, 3, 6 }, { 4, 4, 4 } } };
    return t;
}
constexpr int defaultTonnetzIndex = 9; // (3,4,5)

// ---- geometry --------------------------------------------------------------------------------
struct Pt { double x = 0, y = 0; };

inline Pt logicalToSvg (Node n)
{
    // Fifths run left to right, major thirds up and to the right (for 3,4,5), so major triads point up.
    return { -(n.y + n.x / 2.0) * baseSize, -n.x * xstep * baseSize };
}

// ---- pitch mapping ---------------------------------------------------------------------------
inline int noteId (Node n, const Intervals& iv) { return mod (-n.x * iv[0] + n.y * iv[2], 12); }
inline int rawPitch (Node n, const Intervals& iv) { return 81 - n.x * iv[0] + n.y * (iv[2] - 12); }
inline int pitchToId (int midiPitch) { return mod (midiPitch + 3, 12); }

inline const char* noteNameUtf8 (int id)
{
    static const char* names[12] = { "A", "A\xE2\x99\xAF", "B", "C", "C\xE2\x99\xAF", "D",
                                     "D\xE2\x99\xAF", "E", "F", "F\xE2\x99\xAF", "G", "G\xE2\x99\xAF" };
    return names[mod (id, 12)];
}

// Shift a set of raw pitches by whole octaves so that their mean lands as close as possible to
// `centre`, then clamp to the valid MIDI range (by octave, keeping pitch classes).
inline std::vector<int> placeInRegister (std::vector<int> pitches, int centre)
{
    if (pitches.empty()) return pitches;
    double mean = std::accumulate (pitches.begin(), pitches.end(), 0.0) / (double) pitches.size();
    int shift = (int) std::lround ((centre - mean) / 12.0) * 12;
    for (auto& p : pitches) p += shift;
    int lo = *std::min_element (pitches.begin(), pitches.end());
    int hi = *std::max_element (pitches.begin(), pitches.end());
    while (lo < 0)   { for (auto& p : pitches) p += 12; lo += 12; hi += 12; }
    while (hi > 127) { for (auto& p : pitches) p -= 12; lo -= 12; hi -= 12; }
    for (auto& p : pitches) p = std::clamp (p, 0, 127);
    return pitches;
}

// Pitches to play for a clicked lattice element (nodes = 1 note, 2 dichord, 3 trichord).
inline std::vector<int> pitchesForNodes (const std::vector<Node>& nodes, const Intervals& iv,
                                         int centre, bool doubleRoot)
{
    std::vector<int> p;
    for (auto& n : nodes) p.push_back (rawPitch (n, iv));
    if (doubleRoot && p.size() == 3)
        p.push_back (*std::min_element (p.begin(), p.end()) + 12);
    return placeInRegister (std::move (p), centre);
}

// ---- lattice element lists -------------------------------------------------------------------
inline std::string genKey (const std::vector<Node>& nodes)
{
    std::string s;
    for (size_t i = 0; i < nodes.size(); ++i)
    {
        if (i) s += ' ';
        s += std::to_string (nodes[i].x) + "," + std::to_string (nodes[i].y);
    }
    return s;
}

inline std::vector<Node> triangleA (Node n) { return { n, { n.x + 1, n.y }, { n.x, n.y + 1 } }; }
inline std::vector<Node> triangleB (Node n) { return { n, { n.x - 1, n.y + 1 }, { n.x, n.y + 1 } }; }

inline std::array<std::vector<Node>, 3> dichordsAt (Node n)
{
    return { { { n, { n.x + 1, n.y } }, { n, { n.x, n.y + 1 } }, { n, { n.x - 1, n.y + 1 } } } };
}

// The smallest patch of the lattice that holds every chord the interval set can make (the view centres on it): `cols` x `rows` cells
// (a cell is one upward and one downward triangle), one cell per reachable pitch class. Cell corners are
// addressed as (a, b): a steps to the right, b steps up and to the right. Notes repeat only along the border.
struct Domain
{
    int cols = 1, rows = 1, a0 = 0, b0 = 0;

    static Node node (int a, int b) { return { b, -a - b }; }
    Node corner (int i, int j) const { return node (a0 + i, b0 + j); }

    std::vector<Node> nodes() const
    {
        std::vector<Node> v;
        for (int j = 0; j <= rows; ++j)
            for (int i = 0; i <= cols; ++i) v.push_back (corner (i, j));
        return v;
    }
    std::vector<std::vector<Node>> triangles() const
    {
        std::vector<std::vector<Node>> v;
        for (int j = 0; j < rows; ++j)
            for (int i = 0; i < cols; ++i)
            {
                v.push_back ({ corner (i, j), corner (i + 1, j), corner (i, j + 1) });         // points up
                v.push_back ({ corner (i + 1, j + 1), corner (i, j + 1), corner (i + 1, j) }); // points down
            }
        return v;
    }
    std::vector<std::vector<Node>> edges() const
    {
        std::vector<std::vector<Node>> v;
        for (int j = 0; j <= rows; ++j)
            for (int i = 0; i <= cols; ++i)
            {
                if (i < cols) v.push_back ({ corner (i, j), corner (i + 1, j) });
                if (j < rows) v.push_back ({ corner (i, j), corner (i, j + 1) });
                if (i < cols && j < rows) v.push_back ({ corner (i + 1, j), corner (i, j + 1) });
            }
        return v;
    }
};

inline Domain domainFor (const Intervals& iv)
{
    const int stepA = noteId (Domain::node (1, 0), iv), stepB = noteId (Domain::node (0, 1), iv);
    const int count = 12 / std::gcd (std::gcd (iv[0], iv[1]), std::gcd (iv[2], 12));
    Domain best;
    double bestScore = 1.0e9;
    for (int cols = 1; cols <= count; ++cols)
    {
        if (count % cols != 0) continue;
        const int rows = count / cols;
        unsigned seen = 0;
        int distinct = 0;
        for (int j = 0; j < rows; ++j)
            for (int i = 0; i < cols; ++i)
            {
                const unsigned bit = 1u << mod (i * stepA + j * stepB, 12);
                if ((seen & bit) == 0) { seen |= bit; ++distinct; }
            }
        if (distinct != count) continue;
        // the most nearly square shape on screen
        const double score = std::abs (std::log ((cols + rows * 0.5) / (rows * xstep)));
        if (score < bestScore) { bestScore = score; best.cols = cols; best.rows = rows; }
    }
    // put C two steps in from the bottom left, so the seven chords of C major sit together
    for (int b = 0; b < 12; ++b)
        for (int a = 0; a < 12; ++a)
            if (noteId (Domain::node (a, b), iv) == 3) { best.a0 = a - 2; best.b0 = b; return best; }
    return best;
}

// Nodes whose svg position falls inside [xmin,xmax] x [ymin,ymax] (svg units).
inline std::vector<Node> nodesInBounds (double xmin, double ymin, double xmax, double ymax)
{
    std::vector<Node> out;
    const int x0 = (int) std::floor (-ymax / (baseSize * xstep)), x1 = (int) std::ceil (-ymin / (baseSize * xstep));
    for (int xi = x0; xi <= x1; ++xi)
    {
        const int y0 = (int) std::floor (-xmax / baseSize - xi / 2.0), y1 = (int) std::ceil (-xmin / baseSize - xi / 2.0);
        for (int yi = y0; yi <= y1; ++yi) out.push_back ({ xi, yi });
    }
    return out;
}

// ---- chord naming (port of chordDisplay.js) --------------------------------------------------
inline std::string chordName (const std::array<int, 12>& count)
{
    int noteCount = 0;
    for (int c : count) noteCount += c > 0 ? 1 : 0;
    if (noteCount <= 2) return {};

    int root = 0;
    while (count[(size_t) root] == 0) ++root;
    bool m = false;
    auto has = [&] (int i) { return count[(size_t) (i % 12)] > 0; };
    if (has (root + 3)) m = true;
    if (m && has (root + 8)) { root = (root + 8) % 12; m = false; }
    else if (! m && ! has (root + 5) && has (root + 9)) { root = (root + 9) % 12; m = true; }
    if (has (root + 5))
    {
        if (has (root + 8))      { root = (root + 5) % 12; m = true; }
        else if (has (root + 9)) { root = (root + 5) % 12; }
    }
    static const char* ext[12] = { "", "b9", "9", "", "", "sus4", "b5", "", "#5", "6", "7", "\xE2\x96\xB3" "7" };
    std::string s = noteNameUtf8 (root);
    if (m) s += "m";
    for (int i = 0; i < 12; ++i)
        if (has (root + i)) s += ext[i];
    return s;
}

// ---- chord naming for any set of sounding pitches ----------------------------------------------
// Understands triads (major, minor, dim, aug, sus2, sus4), sevenths, 9th/11th/13th chords, "6", "add9", "add11",
// simple alterations (b9, #9, #11, b13 ...) and slash chords. Returns "" for fewer than three distinct notes
// or when no chord can be recognised. `pitches` are MIDI notes.
inline std::string describeChord (const std::vector<int>& pitches)
{
    if (pitches.empty()) return {};
    const int bass = *std::min_element (pitches.begin(), pitches.end());
    unsigned pcs = 0;
    for (int p : pitches) pcs |= 1u << mod (p, 12);
    if (std::bitset<12> (pcs).count() < 3) return {};

    std::string bestName;
    int bestScore = 1 << 30;
    for (int r = 0; r < 12; ++r)
    {
        if (! (pcs >> r & 1u)) continue;
        auto has = [&] (int d) { return (pcs >> mod (r + d, 12) & 1u) != 0; };
        const bool maj3 = has (4), min3 = has (3);
        const bool sus4 = ! maj3 && ! min3 && has (5);
        const bool sus2 = ! maj3 && ! min3 && ! has (5) && has (2);
        if (! (maj3 || min3 || sus4 || sus2)) continue;
        const bool p5 = has (7);
        const bool dimTriad = min3 && has (6) && ! p5;
        const bool augTriad = maj3 && has (8) && ! p5;

        unsigned used = 1u; // bit d = interval d above the root explained by the name
        if (maj3) used |= 1u << 4;
        if (min3) used |= 1u << 3;
        if (sus4) used |= 1u << 5;
        if (sus2) used |= 1u << 2;
        if (p5) used |= 1u << 7;
        if (dimTriad) used |= 1u << 6;
        if (augTriad) used |= 1u << 8;

        int sev = 0; // 0 none, 10 minor 7th, 11 major 7th, 9 diminished 7th
        if (has (11)) sev = 11;
        else if (has (10)) sev = 10;
        else if (dimTriad && has (9)) sev = 9;
        if (sev) used |= 1u << sev;
        const bool n9 = has (2) && ! sus2;
        const bool n11 = has (5) && ! sus4;
        const bool n13 = has (9) && sev != 9;
        if (n9) used |= 1u << 2;
        if (n11) used |= 1u << 5;
        if (n13) used |= 1u << 9;

        std::string q;
        auto num = [&] { return n13 ? 13 : n11 ? 11 : n9 ? 9 : 7; };
        if (dimTriad)
            q = sev == 9 ? "dim7" : sev == 10 ? "m7b5" : sev == 11 ? "dim(maj7)" : "dim";
        else if (augTriad)
            q = sev == 11 ? "maj7#5" : sev == 10 ? "aug7" : "aug";
        else
        {
            const std::string lead = min3 ? "m" : "";
            const std::string tail = sus4 ? "sus4" : sus2 ? "sus2" : "";
            if (sev == 0)
            {
                q = lead + tail;
                if (n13 && n9) q += "6/9";
                else if (n13) q += "6";
                else if (n9) q += "add9";
                else if (n11) q += "add11";
            }
            else if (min3)
                q = sev == 11 ? "m(maj" + std::to_string (num()) + ")" : "m" + std::to_string (num());
            else
                q = (sev == 11 ? "maj" : "") + std::to_string (num()) + tail;
        }

        // notes the name does not explain become alterations
        std::string alt;
        int leftover = 0;
        for (int d = 1; d < 12; ++d)
            if (has (d) && ! (used >> d & 1u))
            {
                ++leftover;
                static const char* names[12] = { "", "b9", "", "#9", "", "", "#11", "", "b13", "", "b7", "" };
                if (*names[d]) alt += (alt.empty() ? "" : ",") + std::string (names[d]);
            }
        if (! alt.empty()) q += "(" + alt + ")";

        int score = leftover * 10 + (mod (bass, 12) != r ? 1 : 0);
        if (score < bestScore)
        {
            bestScore = score;
            bestName = noteNameUtf8 (pitchToId (r)) + q;
            if (mod (bass, 12) != r) bestName += "/" + std::string (noteNameUtf8 (pitchToId (bass)));
        }
    }
    return bestName;
}

// ---- "trace trajectory" (port of trajectory.js, cleaned up) ---------------------------------
// ---- scales and the set of "enabled" (playable) elements -------------------------------------
struct Scale
{
    const char* name;
    std::vector<int> steps; // semitones above the root
};

inline const std::vector<Scale>& scales()
{
    static const std::vector<Scale> s {
        { "Major", { 0, 2, 4, 5, 7, 9, 11 } },
        { "Natural minor", { 0, 2, 3, 5, 7, 8, 10 } },
        { "Harmonic minor", { 0, 2, 3, 5, 7, 8, 11 } },
        { "Melodic minor", { 0, 2, 3, 5, 7, 9, 11 } },
        { "Dorian", { 0, 2, 3, 5, 7, 9, 10 } },
        { "Phrygian", { 0, 1, 3, 5, 7, 8, 10 } },
        { "Lydian", { 0, 2, 4, 6, 7, 9, 11 } },
        { "Mixolydian", { 0, 2, 4, 5, 7, 9, 10 } },
        { "Locrian", { 0, 1, 3, 5, 6, 8, 10 } },
        { "Major pentatonic", { 0, 2, 4, 7, 9 } },
        { "Minor pentatonic", { 0, 3, 5, 7, 10 } },
        { "Blues", { 0, 3, 5, 6, 7, 10 } },
        { "Whole tone", { 0, 2, 4, 6, 8, 10 } },
        { "Chromatic", { 0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11 } },
        { "Off (manual only)", {} } };
    return s;
}

// Key names, index = pitch class with C = 0 (ASCII on purpose: UI fonts may lack the sharp sign).
inline const char* keyName (int pc)
{
    static const char* n[12] = { "C", "C#/Db", "D", "D#/Eb", "E", "F", "F#/Gb", "G", "G#/Ab", "A", "A#/Bb", "B" };
    return n[mod (pc, 12)];
}

// Nearest note (in semitones) whose pitch class is enabled in `mask` (bit = pitch-class id, A = 0).
// Ties go downwards. Returns -1 when nothing is enabled.
inline int snapToEnabled (int pitch, unsigned mask)
{
    if ((mask & 0xFFFu) == 0) return -1;
    for (int d = 0; d <= 12; ++d)
    {
        int lo = pitch - d, hi = pitch + d;
        if (lo >= 0 && lo <= 127 && (mask >> pitchToId (lo) & 1u)) return lo;
        if (hi >= 0 && hi <= 127 && (mask >> pitchToId (hi) & 1u)) return hi;
    }
    return -1; // only reachable when the note is at the very edge of the MIDI range
}

// Which notes, note pairs and note triples may be played. Elements are identified by the set of
// pitch-class ids they contain (id 0 = A), so every copy of a note on the lattice shares one state.
class EnabledSet
{
public:
    static bool containsNote (const std::string& k, int n)
    {
        size_t start = 0;
        while (start <= k.size())
        {
            size_t end = k.find (',', start);
            if (end == std::string::npos) end = k.size();
            if (std::stoi (k.substr (start, end - start)) == n) return true;
            start = end + 1;
        }
        return false;
    }

    static std::string key (std::vector<int> ids)
    {
        for (auto& i : ids) i = mod (i, 12);
        std::sort (ids.begin(), ids.end());
        ids.erase (std::unique (ids.begin(), ids.end()), ids.end());
        std::string s;
        for (size_t i = 0; i < ids.size(); ++i) s += (i ? "," : "") + std::to_string (ids[i]);
        return s;
    }

    bool isEnabled (const std::vector<int>& ids) const { return on.count (key (ids)) > 0; }

    // Toggling a single note also derives its chords: enabling a note enables every pair and triple made only of
    // enabled notes that includes it; disabling a note disables every pair and triple that uses it.
    // Toggling a pair or a triple only affects that one element (a per-chord override).
    void toggle (const std::vector<int>& ids)
    {
        const auto k = key (ids);
        const bool single = k.find (',') == std::string::npos;
        if (! single) { if (! on.erase (k)) on.insert (k); return; }
        const int n = std::stoi (k);
        if (on.erase (k))
        {
            for (auto it = on.begin(); it != on.end();)
                it = (containsNote (*it, n) && it->find (',') != std::string::npos) ? on.erase (it) : std::next (it);
            return;
        }
        on.insert (k);
        std::vector<int> notes;
        for (int i = 0; i < 12; ++i) if (on.count (std::to_string (i))) notes.push_back (i);
        for (size_t a = 0; a < notes.size(); ++a)
            for (size_t b = a + 1; b < notes.size(); ++b)
            {
                if (notes[a] == n || notes[b] == n) on.insert (key ({ notes[a], notes[b] }));
                for (size_t c = b + 1; c < notes.size(); ++c)
                    if (notes[a] == n || notes[b] == n || notes[c] == n) on.insert (key ({ notes[a], notes[b], notes[c] }));
            }
    }

    void clear() { on.clear(); }

    // Replaces everything with the notes of the scale and every pair/triple made only of those notes.
    void applyScale (int rootPitchClass, int scaleIndex)
    {
        on.clear();
        const auto& all = scales();
        if (scaleIndex < 0 || scaleIndex >= (int) all.size()) return;
        std::vector<int> ids;
        for (int s : all[(size_t) scaleIndex].steps) ids.push_back (pitchToId (60 + mod (rootPitchClass, 12) + s));
        for (size_t a = 0; a < ids.size(); ++a)
        {
            on.insert (key ({ ids[a] }));
            for (size_t b = a + 1; b < ids.size(); ++b)
            {
                on.insert (key ({ ids[a], ids[b] }));
                for (size_t c = b + 1; c < ids.size(); ++c) on.insert (key ({ ids[a], ids[b], ids[c] }));
            }
        }
    }

    void enableAll() { applyScale (0, 13); } // chromatic

    std::string serialize() const
    {
        std::string s;
        for (auto& k : on) s += (s.empty() ? "" : ";") + k;
        return s;
    }

    void deserialize (const std::string& text)
    {
        on.clear();
        size_t start = 0;
        while (start <= text.size())
        {
            size_t end = text.find (';', start);
            if (end == std::string::npos) end = text.size();
            if (end > start) on.insert (text.substr (start, end - start));
            start = end + 1;
        }
    }

    size_t size() const { return on.size(); }

private:
    std::set<std::string> on;
};

// ---- one-finger chords -------------------------------------------------------------------------
// Every lattice triangle has a root: the pitch class of its third node (the site labels chords the
// same way). For a Tonnetz (a,b,c) and root r there are two triangles:
//   type A (right-pointing; major in 3-4-5): { r, r+b, r-c }
//   type B (left-pointing;  minor in 3-4-5): { r, r+a, r-c }
// A chord is available when its triangle is enabled.
struct ChordSlot
{
    unsigned a = 0, b = 0; // pitch-class masks (bit = id); 0 = not enabled / identical to type A
};

// `has (mask)` says whether the element made of those pitch classes is playable.
template <typename Has>
std::array<ChordSlot, 12> deriveChords (const Intervals& iv, Has has)
{
    std::array<ChordSlot, 12> out {};
    auto bits = [] (int x, int y, int z) { return (1u << mod (x, 12)) | (1u << mod (y, 12)) | (1u << mod (z, 12)); };
    for (int r = 0; r < 12; ++r)
    {
        const unsigned ma = bits (r, r + iv[1], r - iv[2]);
        const unsigned mb = bits (r, r + iv[0], r - iv[2]);
        if (has (ma)) out[(size_t) r].a = ma;
        if (mb != ma && has (mb)) out[(size_t) r].b = mb;
    }
    // A root that has no triangle chord can still get one from the enabled notes themselves: a diminished
    // (r, r+3, r+6) or augmented (r, r+4, r+8) triad whose notes are all enabled. (B in C major: B D F.)
    auto note = [&] (int x) { return has (1u << mod (x, 12)); };
    for (int r = 0; r < 12; ++r)
    {
        auto& slot = out[(size_t) r];
        if (slot.a || slot.b || ! note (r)) continue;
        if (note (r + 3) && note (r + 6)) slot.a = bits (r, r + 3, r + 6);
        else if (note (r + 4) && note (r + 8)) slot.a = bits (r, r + 4, r + 8);
    }
    return out;
}

inline std::array<ChordSlot, 12> enabledChords (const Intervals& iv, const EnabledSet& es)
{
    return deriveChords (iv, [&es] (unsigned mask)
    {
        std::vector<int> ids;
        for (int i = 0; i < 12; ++i) if (mask >> i & 1u) ids.push_back (i);
        return es.isEnabled (ids);
    });
}

// The notes of a scale as a pitch-class-id mask (key: C = 0).
inline unsigned scaleMask (int rootPitchClass, int scaleIndex)
{
    unsigned m = 0;
    const auto& all = scales();
    if (scaleIndex >= 0 && scaleIndex < (int) all.size())
        for (int s : all[(size_t) scaleIndex].steps) m |= 1u << pitchToId (60 + mod (rootPitchClass, 12) + s);
    return m;
}

// Chords of a plain set of notes (every triangle made of those notes is playable).
inline std::array<ChordSlot, 12> chordsFromNotes (const Intervals& iv, unsigned notes)
{
    return deriveChords (iv, [notes] (unsigned mask) { return (mask & notes) == mask; });
}

// preferB = false: type A (major in 3-4-5) wins when both triangles of a root are enabled.
inline unsigned chooseChord (int rootId, const std::array<ChordSlot, 12>& chords, bool preferB)
{
    const auto& s = chords[(size_t) mod (rootId, 12)];
    if (preferB) return s.b ? s.b : s.a;
    return s.a ? s.a : s.b;
}

// The pitch closest to `pitch` (ties downwards) whose pitch class is the root of an enabled chord; -1 if none.
inline int snapToChordRoot (int pitch, const std::array<ChordSlot, 12>& chords, bool preferB)
{
    for (int d = 0; d <= 12; ++d)
        for (int cand : { pitch - d, pitch + d })
            if (cand >= 0 && cand <= 127 && chooseChord (pitchToId (cand), chords, preferB) != 0) return cand;
    return -1;
}

struct Voicing
{
    std::array<int, 8> n {};
    int count = 0;
    void add (int p) { if (count < 8) n[(size_t) count++] = p; }
    void sort() { std::sort (n.begin(), n.begin() + count); }
};

// Voices a chord (pitch-class mask) with `rootPitch` as its root. Without `prev` the chord is in root
// position above the root. With `prev` the inversion and octave closest to the previous chord is used,
// kept inside [lo, hi]. Optionally doubles the lowest note an octave higher (as the website does).
inline Voicing voiceChord (int rootPitch, unsigned mask, const Voicing* prev, int lo, int hi, bool doubleRoot)
{
    std::array<int, 3> off {};
    int k = 0;
    off[(size_t) k++] = 0;
    const int rootId = pitchToId (rootPitch);
    for (int d = 1; d < 12 && k < 3; ++d)
        if (mask >> mod (rootId + d, 12) & 1u) off[(size_t) k++] = d;
    const int count = k; // normally 3

    std::array<int, 4> best {};
    bool haveBest = false;
    if (prev && prev->count > 0)
    {
        int bestCost = 1 << 30;
        for (int inv = 0; inv < count; ++inv)
            for (int shift : { -12, 0, 12 })
            {
                std::array<int, 4> cand {};
                for (int j = 0; j < count; ++j)
                {
                    int idx = inv + j;
                    cand[(size_t) j] = rootPitch + off[(size_t) (idx % count)] + (idx >= count ? 12 : 0) + shift;
                }
                if (cand[0] < lo || cand[(size_t) count - 1] > hi || cand[0] < 0 || cand[(size_t) count - 1] > 127) continue;
                int cost = 0;
                for (int j = 0; j < std::min (count, prev->count); ++j) cost += std::abs (cand[(size_t) j] - prev->n[(size_t) j]);
                cost = cost * 4 + inv + (shift != 0 ? 1 : 0); // tie-break towards root position / no shift
                if (cost < bestCost) { bestCost = cost; best = cand; haveBest = true; }
            }
    }
    if (! haveBest)
        for (int j = 0; j < count; ++j) best[(size_t) j] = rootPitch + off[(size_t) j];

    Voicing v;
    for (int j = 0; j < count; ++j) v.add (best[(size_t) j]);
    while (v.n[(size_t) v.count - 1] > 127) for (int j = 0; j < v.count; ++j) v.n[(size_t) j] -= 12;
    if (doubleRoot && v.n[0] + 12 <= 127) v.add (v.n[0] + 12);
    v.sort();
    return v;
}

// ---- chord colour and richness ------------------------------------------------------------------
// "Colour" reshapes the basic three-note chord, "richness" stacks more notes on top of it:
//   colour:   0 plain (the Tonnetz triangle), 1 sus (floaty), 2 dim (tense), 3 aug (dreamy)
//   richness: 0 triad, 1 + 7th, 2 + 9th, 3 + 11th, 4 + 13th
// The extra notes prefer notes that are enabled, so the chord stays inside the scale you set up;
// if none of the candidates is enabled a sensible default is used.
enum ChordColour { colourPlain = 0, colourSus = 1, colourDim = 2, colourAug = 3 };

// Semitone offsets above the root (ascending, first is 0). `triadMask` (pitch-class id mask of the plain
// chord) is only used for colourPlain; for the other colours the shape is defined by the colour itself.
inline std::vector<int> buildChordIntervals (int rootPitch, unsigned triadMask, int colour, int richness, unsigned enabledMask)
{
    const int rootId = pitchToId (rootPitch);
    std::vector<int> iv { 0 };
    if (colour == colourSus) { iv.push_back (5); iv.push_back (7); }
    else if (colour == colourDim) { iv.push_back (3); iv.push_back (6); }
    else if (colour == colourAug) { iv.push_back (4); iv.push_back (8); }
    else
    {
        for (int d = 1; d < 12; ++d)
            if (triadMask >> mod (rootId + d, 12) & 1u) iv.push_back (d);
        if (iv.size() != 3) return {};
    }
    auto has = [&] (int d) { return (enabledMask >> mod (rootId + d, 12) & 1u) != 0; };
    auto inChord = [&] (int d) { for (int x : iv) if (mod (x, 12) == mod (d, 12)) return true; return false; };
    auto pick = [&] (std::initializer_list<int> cands) // first enabled candidate, else the first (the default)
    {
        for (int c : cands) if (has (c)) return c;
        return *cands.begin();
    };
    auto add = [&] (int semis, int octaveOffset) { if (! inChord (semis)) iv.push_back (semis + octaveOffset); };

    const bool dim = colour == colourDim || (colour == colourPlain && std::find (iv.begin(), iv.end(), 3) != iv.end()
                                                                       && std::find (iv.begin(), iv.end(), 6) != iv.end());
    const bool minorish = std::find (iv.begin(), iv.end(), 3) != iv.end();
    if (richness >= 1) add (dim ? pick ({ 9, 10 }) : (minorish ? pick ({ 10, 11 }) : pick ({ 11, 10 })), 0);
    if (richness >= 2) add (pick ({ 2, 1, 3 }), 12);
    if (richness >= 3) add (pick ({ 5, 6, 4 }), 12);
    if (richness >= 4) add (pick ({ 9, 8, 10 }), 12);
    std::sort (iv.begin(), iv.end());
    return iv;
}

// Voices the chord given by `iv` (offsets above `rootPitch`). Without `prev` it stays in root position.
// With `prev` the inversion/octave closest to the previous chord is used, kept inside [lo, hi].
inline Voicing voiceIntervals (int rootPitch, const std::vector<int>& iv, const Voicing* prev, int lo, int hi, bool doubleRoot)
{
    Voicing v;
    if (iv.empty()) return v;
    const int count = (int) std::min<size_t> (iv.size(), 7);
    std::vector<int> best;
    if (prev && prev->count > 0)
    {
        int bestCost = 1 << 30;
        for (int inv = 0; inv < count; ++inv)
            for (int shift : { -12, 0, 12 })
            {
                std::vector<int> cand;
                for (int j = 0; j < count; ++j)
                    cand.push_back (rootPitch + iv[(size_t) j] + (j < inv ? 12 : 0) + shift);
                std::sort (cand.begin(), cand.end());
                if (cand.front() < lo || cand.back() > hi || cand.front() < 0 || cand.back() > 127) continue;
                int cost = 0;
                for (int j = 0; j < std::min (count, prev->count); ++j) cost += std::abs (cand[(size_t) j] - prev->n[(size_t) j]);
                cost = cost * 4 + inv + (shift != 0 ? 1 : 0);
                if (cost < bestCost) { bestCost = cost; best = cand; }
            }
    }
    if (best.empty())
        for (int j = 0; j < count; ++j) best.push_back (rootPitch + iv[(size_t) j]);
    while (best.back() > 127) for (auto& p : best) p -= 12;
    for (int p : best) if (p >= 0) v.add (p);
    if (doubleRoot && v.count > 0 && v.n[0] + 12 <= 127) v.add (v.n[0] + 12);
    v.sort();
    return v;
}

// Voices the chord inside the 12-note window [start, start + 12): every chord note once, the one-octave
// inversion that fits the window (this is what a hand's "plays" bar shows). The optional doubled root goes
// an octave above the lowest note.
inline Voicing voiceInWindow (int rootPitch, const std::vector<int>& iv, int start, bool doubleRoot)
{
    Voicing v;
    std::array<bool, 12> seen {};
    int used = 0;
    for (int off : iv)
    {
        const int pc = ((rootPitch + off) % 12 + 12) % 12;
        if (seen[(size_t) pc] || used >= 7) continue;
        seen[(size_t) pc] = true;
        ++used;
        const int n = start + ((pc - start) % 12 + 12) % 12;
        if (n >= 0 && n <= 127) v.add (n);
    }
    v.sort();
    if (doubleRoot && v.count > 0 && v.n[0] + 12 <= 127) v.add (v.n[0] + 12);
    v.sort();
    return v;
}

// status: -1 = free (caller decides), 0 inactive, 1 visited earlier, 2 active now
class Trace
{
public:
    std::function<void (Node)> onActivate; // used by the view to auto-pan

    void reset (const Intervals& newIv)
    {
        iv = newIv;
        trajectory.clear(); active.clear(); visited.clear(); lastChords.clear();
    }

    int nodeStatus (Node n) const
    {
        if (isActive (n)) return 2;
        return visited.count (genKey ({ n })) ? 1 : 0;
    }

    int chordStatus (const std::vector<Node>& nodes) const
    {
        bool all = true;
        for (auto& n : nodes) all = all && isActive (n);
        if (all) return 2;
        return visited.count (genKey (nodes)) ? 1 : 0;
    }

    // A click on the lattice: we know exactly which node each pitch belongs to.
    void addWithOrigin (int pitch, const std::vector<Node>& origin)
    {
        for (auto& n : origin)
            if (noteId (n, iv) == pitchToId (pitch)) { activate (n); break; }
        updateChords();
    }

    // Notes of unknown origin (clock clicks, host MIDI): find the most natural nodes.
    void addChord (const std::vector<int>& pitches)
    {
        std::set<int> notes;
        int g = std::gcd (std::gcd (iv[0], iv[1]), std::gcd (iv[2], 12));
        for (int p : pitches)
        {
            int id = mod (p - 9, 12);
            if (id % g == 0) notes.insert (id);
        }
        if (! notes.empty())
        {
            bool done = false;
            for (int i = (int) lastChords.size() - 1; i >= 0 && ! done; --i)
            {
                std::vector<Placed> prev;
                for (auto& n : lastChords[(size_t) i]) prev.push_back ({ noteId (n, iv), n });
                if (auto placed = placeNextToChord (notes, prev)) { for (auto& n : *placed) activate (n); done = true; }
            }
            if (! done) placeFallback (notes);
        }
        updateChords();
    }

    void removeActive (const std::vector<int>& pitches)
    {
        for (int p : pitches)
        {
            auto it = std::find_if (active.begin(), active.end(), [&] (Node n) { return noteId (n, iv) == pitchToId (p); });
            if (it != active.end())
            {
                trajectory.push_back (*it);
                active.erase (it);
            }
        }
    }

    const std::vector<Node>& getActive() const { return active; }

    // Closest node (axial distance) to `from` carrying pitch-class id `note`.
    Node closestNode (Node from, int note) const
    {
        Node best = from;
        int bestD = 1 << 30;
        for (int dx = -12; dx <= 12; ++dx)
            for (int dy = -12; dy <= 12; ++dy)
            {
                Node c { from.x + dx, from.y + dy };
                if (noteId (c, iv) != note) continue;
                int d = std::max ({ std::abs (dx), std::abs (dy), std::abs (dx + dy) });
                if (d < bestD) { bestD = d; best = c; }
            }
        return best;
    }

private:
    struct Placed { int note; Node coords; };

    Intervals iv { 3, 4, 5 };
    std::vector<Node> trajectory, active;
    std::set<std::string> visited;
    std::vector<std::vector<Node>> lastChords;

    bool isActive (Node n) const { return std::find (active.begin(), active.end(), n) != active.end(); }

    void activate (Node n)
    {
        trajectory.push_back (n);
        active.push_back (n);
        visited.insert (genKey ({ n }));
        if (onActivate) onActivate (n);
    }

    void updateChords()
    {
        auto on = [&] (Node n) { return isActive (n); };
        for (auto n : active)
        {
            for (auto d : { Node { 1, 0 }, Node { 0, 1 }, Node { -1, 1 } })
                if (on ({ n.x + d.x, n.y + d.y }))
                    visited.insert (genKey ({ n, { n.x + d.x, n.y + d.y } }));
            if (on ({ n.x + 1, n.y }) && on ({ n.x, n.y + 1 }))
                visited.insert (genKey (triangleA (n)));
            if (on ({ n.x - 1, n.y + 1 }) && on ({ n.x, n.y + 1 }))
                visited.insert (genKey (triangleB (n)));
        }
        lastChords.push_back (active);
        if (lastChords.size() > 64) lastChords.erase (lastChords.begin());
    }

    // A node for `note` adjacent to `pos` along one of the three lattice axes, if the interval fits.
    std::optional<Placed> placeNextToNote (int note, const Placed& pos) const
    {
        static const Node fwd[3] = { { -1, 0 }, { 1, -1 }, { 0, 1 } };
        static const Node bwd[3] = { { 1, 0 }, { -1, 1 }, { 0, -1 } };
        int interval = mod (note - pos.note, 12);
        for (int i = 0; i < 3; ++i)
            if (iv[(size_t) i] == interval) return Placed { note, { pos.coords.x + fwd[i].x, pos.coords.y + fwd[i].y } };
        interval = 12 - interval;
        for (int i = 0; i < 3; ++i)
            if (iv[(size_t) i] == interval) return Placed { note, { pos.coords.x + bwd[i].x, pos.coords.y + bwd[i].y } };
        return std::nullopt;
    }

    // Grow `positions` until every note in `remaining` is placed (or no progress is possible).
    bool placeRest (std::vector<Placed>& positions, std::set<int> remaining) const
    {
        bool progress = true;
        while (progress && ! remaining.empty())
        {
            progress = false;
            for (auto it = remaining.begin(); it != remaining.end();)
            {
                std::optional<Placed> np;
                for (auto& p : positions)
                    if ((np = placeNextToNote (*it, p))) break;
                if (np) { positions.push_back (*np); it = remaining.erase (it); progress = true; }
                else ++it;
            }
        }
        return remaining.empty();
    }

    std::optional<std::vector<Node>> placeNextToChord (const std::set<int>& notes, const std::vector<Placed>& prev) const
    {
        std::vector<Placed> matched;
        std::set<int> remaining = notes;
        for (auto& p : prev)
            if (remaining.count (p.note)) { matched.push_back (p); remaining.erase (p.note); }
        if (matched.empty()) return std::nullopt;
        auto positions = matched;
        if (! placeRest (positions, remaining)) return std::nullopt;
        std::vector<Node> out;
        for (auto& p : positions) out.push_back (p.coords);
        return out;
    }

    void placeFallback (std::set<int> notes)
    {
        while (! notes.empty())
        {
            int note = *notes.begin();
            notes.erase (notes.begin());
            Node ref = trajectory.empty() ? Node { 0, 0 } : trajectory.back();
            Node n = closestNode (ref, note);
            std::vector<Placed> positions { { note, n } };
            std::set<int> rest = notes;
            bool ok = placeRest (positions, rest);
            for (auto& p : positions) activate (p.coords);
            if (ok) return;
            for (auto& p : positions) notes.erase (p.note);
        }
    }
};

// ---- arpeggiator / strum helpers ------------------------------------------------------------
enum ArpMode { arpUp = 0, arpDown, arpUpDown, arpRandom };

// Which pool entry (0..n-1, pool sorted low to high) the arpeggiator plays on step `step`.
// `randomValue` (0..n-1) is only used by the random mode.
inline int arpIndex (int mode, int step, int n, int randomValue = 0)
{
    if (n <= 0) return 0;
    if (step < 0) step = 0;
    switch (mode)
    {
        case arpDown: return n - 1 - step % n;
        case arpUpDown:
        {
            const int period = n > 1 ? 2 * n - 2 : 1; // the end notes are not repeated
            const int k = step % period;
            return k < n ? k : period - k;
        }
        case arpRandom: return randomValue < 0 ? 0 : (randomValue >= n ? n - 1 : randomValue);
        default: return step % n;
    }
}

// Length of one arpeggiator step in beats (quarter notes). rate 0 = 1/4, 1 = 1/8, 2 = 1/16.
inline double arpStepBeats (int rate) { return rate <= 0 ? 1.0 : (rate == 1 ? 0.5 : 0.25); }

// Gap between strummed notes in milliseconds. speed 0..4 (shown to the user as 1..5; 5 is the slowest).
inline double strumGapMs (int speed)
{
    static const double ms[5] = { 10.0, 20.0, 35.0, 55.0, 85.0 };
    return ms[speed < 0 ? 0 : (speed > 4 ? 4 : speed)];
}

} // namespace tn
