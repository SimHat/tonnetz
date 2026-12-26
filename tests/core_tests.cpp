// SPDX-License-Identifier: GPL-3.0-or-later
// Checks the pure Tonnetz logic against facts visible on thetonnetz.com.
#include <cstdio>
#include "TonnetzCore.h"

static int failures = 0;
#define CHECK(cond) do { if (! (cond)) { std::printf ("FAIL line %d: %s\n", __LINE__, #cond); ++failures; } } while (0)

int main()
{
    using namespace tn;
    const Intervals t345 = tonnetze()[(size_t) defaultTonnetzIndex];
    CHECK (t345 == (Intervals { 3, 4, 5 }));

    // screenshot of the site: column x=3,y=0 is "C"; x=1,y=0 is "F#"
    CHECK (std::string (noteNameUtf8 (noteId ({ 3, 0 }, t345))) == "C");
    CHECK (noteId ({ 1, 0 }, t345) == 9);
    CHECK (pitchToId (81) == 0 && rawPitch ({ 0, 0 }, t345) == 81); // A5 at the origin

    // every lattice triangle is a major or minor triad in (3,4,5)
    for (int x = -4; x <= 4; ++x)
        for (int y = -4; y <= 4; ++y)
        {
            for (auto& tri : { triangleA ({ x, y }), triangleB ({ x, y }) })
            {
                std::set<int> ids;
                for (auto& n : tri) ids.insert (noteId (n, t345));
                CHECK (ids.size() == 3);
            }
        }

    // F major lives at node (3,0): C, A, F
    {
        auto tri = triangleA ({ 3, 0 });
        std::set<int> ids;
        for (auto& n : tri) ids.insert (noteId (n, t345));
        CHECK ((ids == std::set<int> { 3, 0, 8 }));
    }

    // chord naming
    {
        std::array<int, 12> c {};
        c[3] = c[7] = c[10] = 1; // C E G
        CHECK (chordName (c) == "C");
        std::array<int, 12> m {};
        m[0] = m[3] = m[7] = 1; // A C E
        CHECK (chordName (m) == "Am");
        std::array<int, 12> f {};
        f[0] = f[3] = f[8] = 1; // A C F  (first inversion of F)
        CHECK (chordName (f) == "F");
        std::array<int, 12> two {};
        two[0] = two[3] = 1;
        CHECK (chordName (two).empty());
    }

    // register placement keeps pitch classes and lands near the centre
    {
        auto p = pitchesForNodes (triangleA ({ 3, 0 }), t345, 60, true);
        CHECK (p.size() == 4);
        for (int v : p) CHECK (v >= 0 && v <= 127);
        double mean = 0; for (int v : p) mean += v; mean /= 4;
        CHECK (std::abs (mean - 60) < 12);
        auto single = pitchesForNodes ({ { 7, -3 } }, t345, 60, true);
        CHECK (single.size() == 1 && std::abs (single[0] - 60) <= 6);
        CHECK (pitchToId (single[0]) == noteId ({ 7, -3 }, t345));
    }

    // trace: clicking a triangle marks nodes, dichords and the trichord as visited
    {
        Trace tr; tr.reset (t345);
        auto tri = triangleA ({ 0, 0 });
        for (auto& n : tri) tr.addWithOrigin (rawPitch (n, t345), tri);
        // each addWithOrigin activates the node whose id matches; all three are now active
        CHECK (tr.chordStatus (tri) == 2);
        tr.removeActive ({ rawPitch (tri[0], t345), rawPitch (tri[1], t345), rawPitch (tri[2], t345) });
        CHECK (tr.chordStatus (tri) == 1);
        CHECK (tr.nodeStatus (tri[0]) == 1);
        CHECK (tr.nodeStatus ({ 9, 9 }) == 0);
    }

    // trace with notes of unknown origin: a C major chord should be placed as one triangle
    {
        Trace tr; tr.reset (t345);
        tr.addChord ({ 60, 64, 67 });
        CHECK (tr.getActive().size() == 3);
        std::set<int> ids;
        for (auto& n : tr.getActive()) ids.insert (noteId (n, t345));
        CHECK ((ids == std::set<int> { 3, 7, 10 }));
        // adjacent chord shares notes: F major (F A C) should reuse the existing C node
        Node cNode;
        for (auto& n : tr.getActive()) if (noteId (n, t345) == 3) cNode = n;
        tr.removeActive ({ 60, 64, 67 });
        tr.addChord ({ 65, 69, 72 });
        bool reused = false;
        for (auto& n : tr.getActive()) if (n == cNode) reused = true;
        CHECK (reused);
    }

    // closestNode works for non-trivially connected tonnetze too
    for (auto& iv : tonnetze())
    {
        int g = std::gcd (std::gcd (12, iv[0]), std::gcd (iv[1], iv[2]));
        Trace tr; tr.reset (iv);
        for (int id = 0; id < 12; id += g)
        {
            Node n = tr.closestNode ({ 0, 0 }, id);
            CHECK (noteId (n, iv) == id);
        }
    }

    // snapping incoming notes to enabled pitch classes
    {
        EnabledSet es;
        es.applyScale (0, 0); // C major
        unsigned mask = 0;
    {   // a hand's locked scale: same chords as the lattice would give for that scale
        using namespace tn;
        const auto iv = tonnetze()[9];
        EnabledSet es; es.applyScale (6, 0); // F# major
        const auto x = enabledChords (iv, es), y = chordsFromNotes (iv, scaleMask (6, 0));
        for (size_t r = 0; r < 12; ++r)
            if (x[r].a != y[r].a || x[r].b != y[r].b) { std::printf ("FAIL: chordsFromNotes root %d\n", (int) r); return 1; }
    }
        for (int id = 0; id < 12; ++id) if (es.isEnabled ({ id })) mask |= 1u << id;
        CHECK (snapToEnabled (60, mask) == 60);  // C stays
        CHECK (snapToEnabled (61, mask) == 60);  // C# -> C (tie with D goes down)
        CHECK (snapToEnabled (63, mask) == 62);  // D# -> D
        CHECK (snapToEnabled (66, mask) == 65);  // F# -> F
        CHECK (snapToEnabled (70, mask) == 69);  // A# -> A
        CHECK (snapToEnabled (0, 0) == -1);       // nothing enabled
        for (int p = 0; p < 128; ++p) { int s = snapToEnabled (p, mask); CHECK (s >= 0 && (mask >> pitchToId (s) & 1u) && std::abs (s - p) <= 1); }
        unsigned one = 1u << pitchToId (60); // only C enabled
        CHECK (snapToEnabled (66, one) == 66 - 6 || snapToEnabled (66, one) == 72); // tritone away: either octave
        CHECK (snapToEnabled (127, one) == 120); // MIDI range edge: octave below
    }

    // deriving chords from enabled notes: add F# to C major -> D major (D F# A) and B minor (B D F#) appear
    {
        EnabledSet es;
        es.applyScale (0, 0);
        auto chords = enabledChords (t345, es);
        auto root = [&] (int pc) { return chooseChord (pitchToId (60 + pc), chords, false); };
        CHECK (root (2) != 0 && root (11) != 0);                // D is minor; B has no triangle but a diminished chord is derived from the notes
        es.toggle ({ pitchToId (66) });                          // right-click F#
        chords = enabledChords (t345, es);
        auto mk = [] (std::initializer_list<int> pcs) { unsigned m = 0; for (int pc : pcs) m |= 1u << pitchToId (60 + pc); return m; };
        CHECK (chooseChord (pitchToId (62), chords, false) == mk ({ 2, 6, 9 })); // D major (major-type first)
        CHECK (chooseChord (pitchToId (62), chords, true) == mk ({ 2, 5, 9 }));  // D minor (minor-type first)
        CHECK (chooseChord (pitchToId (71), chords, false) == mk ({ 11, 2, 6 })); // B minor
        es.toggle ({ pitchToId (66) });                          // right-click F# again: they go away
        chords = enabledChords (t345, es);
        CHECK (chooseChord (pitchToId (71), chords, false) == mk ({ 11, 2, 5 })); // back to B diminished (B D F)
        CHECK (chooseChord (pitchToId (62), chords, false) == mk ({ 2, 5, 9 }));  // back to D minor
        // augmented chords are derived the same way: C, E and G# enabled -> an aug chord on each of them
        EnabledSet aug;
        for (int pc : { 0, 4, 8 }) aug.toggle ({ pitchToId (60 + pc) });
        auto ac = enabledChords (t345, aug);
        for (int pc : { 0, 4, 8 }) CHECK (chooseChord (pitchToId (60 + pc), ac, false) == mk ({ 0, 4, 8 }));
        CHECK (chooseChord (pitchToId (62), ac, false) == 0);
    }

    // chord names for any sounding notes
    {
        auto nm = [] (std::vector<int> p) { return describeChord (p); };
        const std::string sh = "\xE2\x99\xAF";
        CHECK (nm ({ 60, 64, 67 }) == "C");
        CHECK (nm ({ 60, 63, 67 }) == "Cm");
        CHECK (nm ({ 60, 64, 67, 71 }) == "Cmaj7");
        CHECK (nm ({ 55, 59, 62, 65 }) == "G7");
        CHECK (nm ({ 62, 65, 69, 72 }) == "Dm7");
        CHECK (nm ({ 60, 64, 67, 71, 74 }) == "Cmaj9");
        CHECK (nm ({ 60, 64, 67, 70, 74 }) == "C9");
        CHECK (nm ({ 60, 64, 67, 71, 74, 77, 81 }) == "Cmaj13");
        CHECK (nm ({ 60, 63, 66 }) == "Cdim");
        CHECK (nm ({ 60, 63, 66, 69 }) == "Cdim7");
        CHECK (nm ({ 47, 50, 53, 57 }) == "Bm7b5");
        CHECK (nm ({ 60, 64, 68 }) == "Caug");
        CHECK (nm ({ 60, 65, 67 }) == "Csus4");
        CHECK (nm ({ 60, 62, 67 }) == "Csus2");
        CHECK (nm ({ 60, 65, 67, 70 }) == "C7sus4");
        CHECK (nm ({ 60, 64, 67, 69 }) == "C6");
        CHECK (nm ({ 60, 64, 67, 74 }) == "Cadd9");
        CHECK (nm ({ 52, 55, 60 }) == "C/E");                   // first inversion
        CHECK (nm ({ 36, 40, 43, 47, 48 }) == "Cmaj7");          // doubled root
        CHECK (nm ({ 61, 65, 68 }) == "C" + sh);                // C# major
        CHECK (nm ({ 60, 64 }).empty() && nm ({}).empty());
    }

    // chord colour and richness (C major enabled)
    {
        EnabledSet es;
        es.applyScale (0, 0);
        unsigned mask = 0;
        for (int pc : { 0, 2, 4, 5, 7, 9, 11 }) mask |= 1u << pitchToId (60 + pc);
        auto chords = enabledChords (t345, es);
        auto tri = [&] (int rootPitch) { return chooseChord (pitchToId (rootPitch), chords, false); };
        using V = std::vector<int>;
        CHECK (buildChordIntervals (60, tri (60), colourPlain, 0, mask) == V ({ 0, 4, 7 }));
        CHECK (buildChordIntervals (60, tri (60), colourPlain, 1, mask) == V ({ 0, 4, 7, 11 }));        // Cmaj7
        CHECK (buildChordIntervals (67, tri (67), colourPlain, 1, mask) == V ({ 0, 4, 7, 10 }));        // G7 (F is in the scale)
        CHECK (buildChordIntervals (62, tri (62), colourPlain, 1, mask) == V ({ 0, 3, 7, 10 }));        // Dm7
        CHECK (buildChordIntervals (60, tri (60), colourPlain, 2, mask) == V ({ 0, 4, 7, 11, 14 }));    // Cmaj9
        CHECK (buildChordIntervals (60, tri (60), colourPlain, 4, mask) == V ({ 0, 4, 7, 11, 14, 17, 21 })); // Cmaj13
        CHECK (buildChordIntervals (71, 0, colourDim, 0, mask) == V ({ 0, 3, 6 }));                     // B dim: any enabled note can be a root
        CHECK (buildChordIntervals (71, 0, colourDim, 1, mask) == V ({ 0, 3, 6, 10 }));                 // half-diminished, stays in key
        CHECK (buildChordIntervals (60, 0, colourAug, 0, mask) == V ({ 0, 4, 8 }));
        CHECK (buildChordIntervals (60, 0, colourSus, 1, mask) == V ({ 0, 5, 7, 11 }));
        CHECK (buildChordIntervals (60, 0, colourPlain, 0, mask).empty());                              // plain needs a triangle
        auto v = voiceIntervals (60, V ({ 0, 4, 7, 11, 14 }), nullptr, 0, 127, false);
        CHECK (v.count == 5 && v.n[0] == 60 && v.n[4] == 74);
        auto w = voiceIntervals (67, V ({ 0, 4, 7, 10 }), &v, 30, 100, false); // G7 voice-led from Cmaj9
        CHECK (w.count == 4 && w.n[0] >= 55 && w.n[3] <= 80);
    }

    // one-finger chords (C major enabled, Tonnetz 3-4-5)
    {
        EnabledSet es;
        es.applyScale (0, 0);
        auto chords = enabledChords (t345, es);
        auto mk = [] (std::initializer_list<int> pcs) { unsigned m = 0; for (int pc : pcs) m |= 1u << pitchToId (60 + pc); return m; };
        CHECK (chooseChord (pitchToId (60), chords, false) == mk ({ 0, 4, 7 }));   // C major
        CHECK (chooseChord (pitchToId (62), chords, false) == mk ({ 2, 5, 9 }));   // D minor
        CHECK (chooseChord (pitchToId (64), chords, false) == mk ({ 4, 7, 11 }));  // E minor
        CHECK (chooseChord (pitchToId (65), chords, false) == mk ({ 5, 9, 0 }));   // F major
        CHECK (chooseChord (pitchToId (67), chords, false) == mk ({ 7, 11, 2 }));  // G major
        CHECK (chooseChord (pitchToId (69), chords, false) == mk ({ 9, 0, 4 }));   // A minor
        CHECK (chooseChord (pitchToId (71), chords, false) == mk ({ 11, 2, 5 }));  // B diminished is not a triangle, but is derived from the notes
        int roots = 0; for (int r = 0; r < 12; ++r) roots += chooseChord (r, chords, false) != 0;
        CHECK (roots == 7);
        CHECK (snapToChordRoot (71, chords, false) == 71); // B has its own (diminished) chord
        CHECK (snapToChordRoot (61, chords, false) == 60); // C# -> C
        // manually enabling the C minor triangle: both types exist for root C
        es.toggle ({ pitchToId (60), pitchToId (63), pitchToId (67) });
        chords = enabledChords (t345, es);
        CHECK (chooseChord (pitchToId (60), chords, false) == mk ({ 0, 4, 7 }));
        CHECK (chooseChord (pitchToId (60), chords, true) == mk ({ 0, 3, 7 }));
        // voicing
        auto v = voiceChord (60, mk ({ 0, 4, 7 }), nullptr, 0, 127, false);
        CHECK (v.count == 3 && v.n[0] == 60 && v.n[1] == 64 && v.n[2] == 67);
        auto vd = voiceChord (60, mk ({ 0, 4, 7 }), nullptr, 0, 127, true);
        CHECK (vd.count == 4 && vd.n[3] == 72);
        auto f = voiceChord (65, mk ({ 5, 9, 0 }), &v, 40, 90, false); // voice-led from C major
        CHECK (f.count == 3 && f.n[0] == 60 && f.n[1] == 65 && f.n[2] == 69); // C F A (2nd inversion)
        auto g = voiceChord (67, mk ({ 7, 11, 2 }), &f, 40, 90, false);
        CHECK (g.count == 3 && g.n[0] >= 59 && g.n[2] <= 72);                   // stays close
    }

    // enabled set + scale snapping
    {
        EnabledSet es;
        es.applyScale (0, 0); // C major
        auto id = [] (int pc) { return pitchToId (60 + pc); };
        CHECK (es.isEnabled ({ id (0) }) && es.isEnabled ({ id (11) }));
        CHECK (! es.isEnabled ({ id (1) }));                       // C# is not in C major
        CHECK (es.isEnabled ({ id (0), id (4), id (7) }));         // C E G
        CHECK (es.isEnabled ({ id (7), id (0), id (4) }));         // order does not matter
        CHECK (! es.isEnabled ({ id (0), id (3), id (7) }));       // Cm needs Eb
        es.toggle ({ id (1) });                                    // right-click adds C#
        CHECK (es.isEnabled ({ id (1) }));
        CHECK (es.isEnabled ({ id (1), id (4) }) && es.isEnabled ({ id (1), id (0), id (4) })); // derived: C#+E, C#+C+E
        es.toggle ({ id (0), id (4), id (7) });                    // and can remove a diatonic chord
        CHECK (! es.isEnabled ({ id (0), id (4), id (7) }));
        EnabledSet copy;
        copy.deserialize (es.serialize());
        CHECK (copy.isEnabled ({ id (1) }) && ! copy.isEnabled ({ id (0), id (4), id (7) }) && copy.size() == es.size());
        // F# major = F# G# A# B C# D# F (pc 6,8,10,11,1,3,5)
        es.applyScale (6, 0);
        for (int pc : { 6, 8, 10, 11, 1, 3, 5 }) CHECK (es.isEnabled ({ id (pc) }));
        for (int pc : { 0, 2, 4, 7, 9 }) CHECK (! es.isEnabled ({ id (pc) }));
        // Ab minor (natural) uses the same notes as B major
        es.applyScale (8, 1);
        for (int pc : { 8, 10, 11, 1, 3, 4, 6 }) CHECK (es.isEnabled ({ id (pc) }));
        // C dorian = Bb major notes
        es.applyScale (0, 4);
        for (int pc : { 0, 2, 3, 5, 7, 9, 10 }) CHECK (es.isEnabled ({ id (pc) }));
        es.applyScale (0, 14); // off
        CHECK (es.size() == 0);
        es.enableAll();
        CHECK (es.isEnabled ({ 0 }) && es.isEnabled ({ 0, 5, 9 }));
    }

    // ---- arpeggiator / strum helpers ----
    {
        auto seq = [] (int mode, int n, int steps) { std::vector<int> r; for (int i = 0; i < steps; ++i) r.push_back (arpIndex (mode, i, n)); return r; };
        CHECK (seq (arpUp, 3, 7) == std::vector<int> ({ 0, 1, 2, 0, 1, 2, 0 }));
        CHECK (seq (arpDown, 3, 7) == std::vector<int> ({ 2, 1, 0, 2, 1, 0, 2 }));
        CHECK (seq (arpUpDown, 3, 9) == std::vector<int> ({ 0, 1, 2, 1, 0, 1, 2, 1, 0 }));
        CHECK (seq (arpUpDown, 2, 5) == std::vector<int> ({ 0, 1, 0, 1, 0 }));
        CHECK (seq (arpUpDown, 1, 3) == std::vector<int> ({ 0, 0, 0 }));
        CHECK (arpIndex (arpRandom, 5, 4, 3) == 3 && arpIndex (arpRandom, 5, 4, 9) == 3);
        CHECK (arpStepBeats (0) == 1.0 && arpStepBeats (1) == 0.5 && arpStepBeats (2) == 0.25);
        CHECK (strumGapMs (0) < strumGapMs (1) && strumGapMs (3) < strumGapMs (4)); // 5 is the slowest
    }

    std::printf (failures ? "%d FAILURES\n" : "all core tests passed\n", failures);
    return failures ? 1 : 0;
}
