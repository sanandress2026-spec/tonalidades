#pragma once
#include <array>
#include <cctype>
#include <string>
#include <vector>

// Teoria musical: escalas mayores y menores, acordes y grados.
namespace theory
{
inline const std::string LETTERS = "CDEFGAB";
constexpr int NAT[7] = { 0, 2, 4, 5, 7, 9, 11 };
inline const char* const ES[7] = { "Do", "Re", "Mi", "Fa", "Sol", "La", "Si" };
inline const char* const ROMAN[7] = { "I", "II", "III", "IV", "V", "VI", "VII" };

// 0 = Mayor, 1 = Menor natural, 2 = Menor armonica, 3 = Menor melodica
constexpr int INTERVALS[4][7] = {
    { 0, 2, 4, 5, 7, 9, 11 },
    { 0, 2, 3, 5, 7, 8, 10 },
    { 0, 2, 3, 5, 7, 8, 11 },
    { 0, 2, 3, 5, 7, 9, 11 } };

inline const std::vector<std::string> MAJOR_KEYS = { "C", "G", "D", "A", "E", "B", "F#", "Db", "Ab", "Eb", "Bb", "F" };
inline const std::vector<std::string> MINOR_KEYS = { "A", "E", "B", "F#", "C#", "G#", "Eb", "Bb", "F", "C", "G", "D" };

inline std::string accSym (int a)
{
    switch (a)
    {
        case 1:  return "#";
        case -1: return "b";
        case 2:  return "##";
        case -2: return "bb";
        default: return "";
    }
}

struct Result
{
    std::array<std::string, 7> notes, chord, grade;
    std::array<int, 7> midi {};
    std::array<std::array<int, 3>, 7> chordMidi {};
    std::array<std::array<std::string, 3>, 7> chordNotes;
    int rootMidi = 60;
};

inline std::string title (const std::string& key, bool minor)
{
    const auto idx = LETTERS.find (key[0]);
    return std::string (ES[idx]) + key.substr (1) + (minor ? " menor" : "")
           + " (" + key + (minor ? "m" : "") + ")";
}

inline Result build (const std::string& key, int type)
{
    const int* iv = INTERVALS[type];
    const size_t r = LETTERS.find (key[0]);
    const int a = key.size() > 1 ? (key[1] == '#' ? 1 : -1) : 0;
    const int rs = (NAT[r] + a + 12) % 12;

    Result res;
    res.rootMidi = 60 + rs;

    for (size_t i = 0; i < 7; ++i)
    {
        const size_t l = (r + i) % 7;
        int ac = ((rs + iv[i]) % 12) - NAT[l];
        ac = ((ac + 6) % 12 + 12) % 12 - 6;
        res.notes[i] = std::string (1, LETTERS[l]) + accSym (ac);
        res.midi[i] = res.rootMidi + iv[i];
    }

    for (size_t i = 0; i < 7; ++i)
    {
        const size_t j = (i + 2) % 7, k = (i + 4) % 7;
        const int a3 = (iv[j] - iv[i] + 12) % 12;
        const int a5 = (iv[k] - iv[i] + 12) % 12;

        std::string q = (a3 == 4 && a5 == 7) ? std::string()
                      : (a3 == 3 && a5 == 7) ? std::string ("m")
                      : (a3 == 3 && a5 == 6) ? std::string ("dim")
                                             : std::string ("aug");
        const bool upper = q.empty() || q == "aug";

        std::string g = ROMAN[i];
        if (! upper)
            for (auto& ch : g)
                ch = (char) std::tolower ((unsigned char) ch);
        if (q == "dim") g += "\xC2\xB0";
        else if (q == "aug") g += "+";

        res.chord[i] = res.notes[i] + q;
        res.grade[i] = g;

        const size_t idx[3] = { i, j, k };
        const int off[3] = { 0, i + 2 < 7 ? 0 : 12, i + 4 < 7 ? 0 : 12 };
        for (size_t n = 0; n < 3; ++n)
        {
            int v = res.midi[idx[n]] + off[n];
            if (v > 83) v -= 12;
            res.chordMidi[i][n] = v;
            res.chordNotes[i][n] = res.notes[idx[n]];
        }
    }
    return res;
}

// Puntua las 24 tonalidades (0-11 mayores, 12-23 menores) segun el peso de cada nota (do=0 ... si=11).
inline void scoreKeys (const float* w, float* out)
{
    for (int idx = 0; idx < 24; ++idx)
    {
        const bool minor = idx >= 12;
        const auto r = build ((minor ? MINOR_KEYS : MAJOR_KEYS)[(size_t) (idx % 12)], minor ? 1 : 0);
        bool in[12] = {};
        for (size_t i = 0; i < 7; ++i)
            in[r.midi[i] % 12] = true;
        const int root = r.midi[0] % 12;
        if (minor)
            in[(root + 11) % 12] = true; // sensible de la menor armonica
        float s = 0.0f;
        for (int p = 0; p < 12; ++p)
            s += in[p] ? w[p] : -w[p];
        s += 0.30f * w[root] + 0.15f * w[(root + 7) % 12]; // desempata mayor/menor relativas
        out[idx] = s;
    }
}
} // namespace theory
