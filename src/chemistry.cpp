#include "chemistry.h"

#include "sciences.h"

#include <QClipboard>
#include <QCoreApplication>
#include <QGuiApplication>
#include <QHash>
#include <QRegularExpression>
#include <algorithm>
#include <cmath>
#include <limits>
#include <numeric>

#define N(text) QT_TRANSLATE_NOOP("Chemistry", text)

namespace {
constexpr double pi = 3.14159265358979323846;

QString tr(const char *text) { return QCoreApplication::translate("Chemistry", text); }

struct Element {
    const char *symbol;
    double mass;
};

// Standard atomic weights (IUPAC, abridged); the mass number of the most
// stable isotope for elements without one.
const Element elementTable[] = {
    {"H", 1.008}, {"He", 4.0026}, {"Li", 6.94}, {"Be", 9.0122}, {"B", 10.81}, {"C", 12.011},
    {"N", 14.007}, {"O", 15.999}, {"F", 18.998}, {"Ne", 20.180}, {"Na", 22.990}, {"Mg", 24.305},
    {"Al", 26.982}, {"Si", 28.085}, {"P", 30.974}, {"S", 32.06}, {"Cl", 35.45}, {"Ar", 39.948},
    {"K", 39.098}, {"Ca", 40.078}, {"Sc", 44.956}, {"Ti", 47.867}, {"V", 50.942}, {"Cr", 51.996},
    {"Mn", 54.938}, {"Fe", 55.845}, {"Co", 58.933}, {"Ni", 58.693}, {"Cu", 63.546}, {"Zn", 65.38},
    {"Ga", 69.723}, {"Ge", 72.630}, {"As", 74.922}, {"Se", 78.971}, {"Br", 79.904}, {"Kr", 83.798},
    {"Rb", 85.468}, {"Sr", 87.62}, {"Y", 88.906}, {"Zr", 91.224}, {"Nb", 92.906}, {"Mo", 95.95},
    {"Tc", 98}, {"Ru", 101.07}, {"Rh", 102.91}, {"Pd", 106.42}, {"Ag", 107.87}, {"Cd", 112.41},
    {"In", 114.82}, {"Sn", 118.71}, {"Sb", 121.76}, {"Te", 127.60}, {"I", 126.90}, {"Xe", 131.29},
    {"Cs", 132.91}, {"Ba", 137.33}, {"La", 138.91}, {"Ce", 140.12}, {"Pr", 140.91}, {"Nd", 144.24},
    {"Pm", 145}, {"Sm", 150.36}, {"Eu", 151.96}, {"Gd", 157.25}, {"Tb", 158.93}, {"Dy", 162.50},
    {"Ho", 164.93}, {"Er", 167.26}, {"Tm", 168.93}, {"Yb", 173.05}, {"Lu", 174.97}, {"Hf", 178.49},
    {"Ta", 180.95}, {"W", 183.84}, {"Re", 186.21}, {"Os", 190.23}, {"Ir", 192.22}, {"Pt", 195.08},
    {"Au", 196.97}, {"Hg", 200.59}, {"Tl", 204.38}, {"Pb", 207.2}, {"Bi", 208.98}, {"Po", 209},
    {"At", 210}, {"Rn", 222}, {"Fr", 223}, {"Ra", 226}, {"Ac", 227}, {"Th", 232.04},
    {"Pa", 231.04}, {"U", 238.03}, {"Np", 237}, {"Pu", 244}, {"Am", 243}, {"Cm", 247},
    {"Bk", 247}, {"Cf", 251}, {"Es", 252}, {"Fm", 257}, {"Md", 258}, {"No", 259},
    {"Lr", 266}, {"Rf", 267}, {"Db", 268}, {"Sg", 269}, {"Bh", 270}, {"Hs", 277},
    {"Mt", 278}, {"Ds", 281}, {"Rg", 282}, {"Cn", 285}, {"Nh", 286}, {"Fl", 289},
    {"Mc", 290}, {"Lv", 293}, {"Ts", 294}, {"Og", 294},
};

// Atomic number, or 0 for an unknown symbol.
int atomicNumber(const QString &symbol) {
    static const QHash<QString, int> numbers = [] {
        QHash<QString, int> map;
        int z = 1;
        for (const Element &element : elementTable)
            map.insert(QString::fromLatin1(element.symbol), z++);
        return map;
    }();
    return numbers.value(symbol, 0);
}

double atomicMass(const QString &symbol) {
    const int z = atomicNumber(symbol);
    return z > 0 ? elementTable[z - 1].mass : 0;
}

// Outer-shell electrons of a main-group element; -1 for the transition
// metals and the f-block, which don't follow the octet rule.
int valenceElectrons(int z) {
    if (z <= 2) return z;
    if (z <= 10) return z - 2;
    if (z <= 18) return z - 10;
    if (z <= 20) return z - 18;
    if (z >= 31 && z <= 36) return z - 28;
    if (z >= 37 && z <= 38) return z - 36;
    if (z >= 49 && z <= 54) return z - 46;
    if (z >= 55 && z <= 56) return z - 54;
    if (z >= 81 && z <= 86) return z - 78;
    if (z >= 87 && z <= 88) return z - 86;
    return -1;
}

// How many bonds an atom usually makes.
int usualValence(const QString &symbol) {
    static const QHash<QString, int> metals = {
        {"Fe", 3}, {"Cr", 3}, {"Al", 3}, {"Au", 3}, {"Co", 2}, {"Ni", 2}, {"Cu", 2},
        {"Zn", 2}, {"Mn", 2}, {"Ag", 1}, {"Ti", 4}, {"Pb", 2}, {"Sn", 2}, {"Hg", 2},
    };
    if (metals.contains(symbol))
        return metals.value(symbol);
    const int z = atomicNumber(symbol);
    const int ve = valenceElectrons(z);
    if (z == 1) return 1;
    if (z == 2) return 0;
    if (ve < 0) return 2;
    if (ve == 8) return 0;
    return ve <= 4 ? ve : 8 - ve;
}

// The most bonds it can make: sulfur in H2SO4 makes six.
int largestValence(const QString &symbol) {
    const int z = atomicNumber(symbol);
    const int ve = valenceElectrons(z);
    if (ve >= 5 && z > 10)
        return ve;
    return std::max(usualValence(symbol), 1);
}

QString elementColor(const QString &symbol) {
    static const QHash<QString, QString> colors = {
        {"H", "#f2f2f2"}, {"C", "#8c8c8c"}, {"N", "#3f63f2"}, {"O", "#f0403a"}, {"F", "#90e050"},
        {"Cl", "#3ad13a"}, {"Br", "#a62929"}, {"I", "#940094"}, {"S", "#f2d630"}, {"P", "#ff8000"},
        {"Na", "#ab5cf2"}, {"K", "#8f40d4"}, {"Li", "#cc80ff"}, {"Mg", "#8aff00"}, {"Ca", "#3dff00"},
        {"Fe", "#e06633"}, {"Cu", "#c88033"}, {"Zn", "#7d80b0"}, {"Si", "#f0c8a0"}, {"B", "#ffb5b5"},
        {"Al", "#bfa6a6"}, {"He", "#d9ffff"}, {"Ne", "#b3e3f5"}, {"Ar", "#80d1e3"}, {"Ag", "#c0c0c0"},
        {"Au", "#ffd123"}, {"Mn", "#9c7ac7"}, {"Cr", "#8a99c7"}, {"Ba", "#00c900"}, {"Pb", "#575961"},
        {"Xe", "#940094"}, {"Hg", "#b8b8d0"}, {"Ni", "#50d050"}, {"Co", "#f090a0"}, {"Ti", "#bfc2c7"},
    };
    return colors.value(symbol, QStringLiteral("#d580ff"));
}

// Covalent radius in ångström, which sets the bond lengths and atom sizes.
double covalentRadius(const QString &symbol) {
    static const QHash<QString, double> radii = {
        {"H", 0.31}, {"C", 0.76}, {"N", 0.71}, {"O", 0.66}, {"F", 0.57}, {"Cl", 1.02}, {"Br", 1.20},
        {"I", 1.39}, {"S", 1.05}, {"P", 1.07}, {"Si", 1.11}, {"B", 0.84}, {"Na", 1.66}, {"K", 2.03},
        {"Mg", 1.41}, {"Ca", 1.76}, {"Al", 1.21}, {"Li", 1.28}, {"He", 0.28}, {"Ne", 0.58},
    };
    return radii.value(symbol, 1.3);
}

QString chargeText(int charge) {
    if (charge == 0)
        return QString();
    static const QString superscripts = QStringLiteral("⁰¹²³⁴⁵⁶⁷⁸⁹");
    QString text;
    if (std::abs(charge) > 1) {
        for (const QChar c : QString::number(std::abs(charge)))
            text += superscripts.at(c.digitValue());
    }
    return text + (charge > 0 ? QStringLiteral("⁺") : QStringLiteral("⁻"));
}

// Typed forms people use, turned into plain ASCII the parser reads:
// subscript digits, superscript charges and the middle dot of a hydrate.
QString normalizeFormula(QString text) {
    static const QString sub = QStringLiteral("₀₁₂₃₄₅₆₇₈₉");
    static const QString sup = QStringLiteral("⁰¹²³⁴⁵⁶⁷⁸⁹");
    QString out;
    bool inCharge = false;
    for (const QChar c : text) {
        const int s = sub.indexOf(c);
        const int p = sup.indexOf(c);
        if (s >= 0) {
            out += QChar('0' + s);
        } else if (p >= 0) {
            if (!inCharge) { out += QLatin1Char('^'); inCharge = true; }
            out += QChar('0' + p);
        } else if (c == QChar(0x207A)) {        // ⁺
            if (!inCharge) out += QLatin1Char('^');
            out += QLatin1Char('+');
            inCharge = true;
        } else if (c == QChar(0x207B)) {        // ⁻
            if (!inCharge) out += QLatin1Char('^');
            out += QLatin1Char('-');
            inCharge = true;
        } else if (c == QChar(0x2212)) {        // − typed as a minus
            out += QLatin1Char('-');
        } else if (c == QChar(0x00B7) || c == QChar(0x2022) || c == QChar(0x22C5)) {
            out += QLatin1Char('*');
        } else if (!c.isSpace()) {
            out += c;
        }
    }
    // A state of matter adds nothing to the formula.
    static const QRegularExpression state(QStringLiteral("\\((aq|s|l|g)\\)$"));
    out.remove(state);
    return out;
}

class FormulaParser {
public:
    FormulaParser(const QString &text) : m_text(text) {}

    bool parse(Chemistry::Counts *counts, QString *error) {
        int charge = 0;
        QString body = m_text;
        // The charge: "^2-", "^+", or signs at the very end, "Na+", "Cl-".
        const int caret = body.indexOf(QLatin1Char('^'));
        if (caret >= 0) {
            static const QRegularExpression pattern(QStringLiteral("^(\\d*)([+-]+)$|^([+-])(\\d+)$"));
            const QRegularExpressionMatch match = pattern.match(body.mid(caret + 1));
            if (!match.hasMatch()) {
                *error = tr(N("Write a charge as ^2+ or ^-"));
                return false;
            }
            if (!match.captured(2).isEmpty()) {
                const int size = match.captured(1).isEmpty() ? match.captured(2).size()
                                                             : match.captured(1).toInt();
                charge = match.captured(2).startsWith(QLatin1Char('+')) ? size : -size;
            } else {
                charge = match.captured(4).toInt() * (match.captured(3) == QLatin1String("+") ? 1 : -1);
            }
            body = body.left(caret);
        } else {
            while (body.endsWith(QLatin1Char('+')) || body.endsWith(QLatin1Char('-'))) {
                charge += body.endsWith(QLatin1Char('+')) ? 1 : -1;
                body.chop(1);
            }
        }
        if (body == QLatin1String("e")) {
            // An electron, as in a half-reaction.
            counts->insert(QStringLiteral("+"), charge == 0 ? -1 : charge);
            return true;
        }
        m_text = body;
        m_position = 0;

        // A hydrate is parts joined by dots, each with its own multiplier.
        while (true) {
            const int multiplier = readNumber(1);
            Chemistry::Counts part;
            if (!parseGroup(&part, error, QChar()))
                return false;
            if (part.isEmpty()) {
                *error = m_position < m_text.size()
                    ? tr(N("Unexpected “%1”")).arg(m_text.at(m_position))
                    : tr(N("Enter a formula"));
                return false;
            }
            for (auto it = part.begin(); it != part.end(); ++it)
                (*counts)[it.key()] += it.value() * multiplier;
            if (m_position < m_text.size() && m_text.at(m_position) == QLatin1Char('*')) {
                ++m_position;
                continue;
            }
            break;
        }
        if (m_position != m_text.size()) {
            *error = tr(N("Unexpected “%1”")).arg(m_text.at(m_position));
            return false;
        }
        if (charge != 0)
            counts->insert(QStringLiteral("+"), charge);
        return true;
    }

private:
    int readNumber(int fallback) {
        int start = m_position;
        while (m_position < m_text.size() && m_text.at(m_position).isDigit())
            ++m_position;
        if (start == m_position)
            return fallback;
        return std::max(1, m_text.mid(start, m_position - start).toInt());
    }

    bool parseGroup(Chemistry::Counts *counts, QString *error, QChar closing) {
        while (m_position < m_text.size()) {
            const QChar c = m_text.at(m_position);
            if (c == QLatin1Char('(') || c == QLatin1Char('[')) {
                const QChar close = c == QLatin1Char('(') ? QLatin1Char(')') : QLatin1Char(']');
                ++m_position;
                Chemistry::Counts inner;
                if (!parseGroup(&inner, error, close))
                    return false;
                if (m_position >= m_text.size() || m_text.at(m_position) != close) {
                    *error = tr(N("A bracket isn't closed"));
                    return false;
                }
                ++m_position;
                const int count = readNumber(1);
                for (auto it = inner.begin(); it != inner.end(); ++it)
                    (*counts)[it.key()] += it.value() * count;
            } else if (c.isUpper()) {
                QString symbol = c;
                ++m_position;
                if (m_position < m_text.size() && m_text.at(m_position).isLower()
                    && atomicNumber(symbol + m_text.at(m_position)) > 0) {
                    symbol += m_text.at(m_position);
                    ++m_position;
                }
                if (atomicNumber(symbol) == 0) {
                    *error = tr(N("Unknown element “%1”")).arg(symbol);
                    return false;
                }
                (*counts)[symbol] += readNumber(1);
            } else if (c.isLower()) {
                *error = tr(N("Element symbols start with a capital letter: H2O, NaCl"));
                return false;
            } else {
                Q_UNUSED(closing);
                return true;
            }
        }
        return true;
    }

    QString m_text;
    int m_position = 0;
};

// One side of a reaction split into species. A plus between species is a
// separator; a plus that ends a species, "Na+ + Cl-", is its charge.
QStringList splitSide(const QString &side) {
    QStringList species;
    QString current;
    for (int i = 0; i < side.size(); ++i) {
        const QChar c = side.at(i);
        if (c != QLatin1Char('+')) {
            current += c;
            continue;
        }
        int back = current.size() - 1;
        while (back >= 0 && current.at(back).isDigit())
            --back;
        const bool afterCaret = back >= 0 && current.at(back) == QLatin1Char('^');
        int ahead = i + 1;
        while (ahead < side.size() && side.at(ahead).isSpace())
            ++ahead;
        const bool lastOfSpecies = ahead >= side.size() || side.at(ahead) == QLatin1Char('+');
        if (afterCaret || lastOfSpecies || current.trimmed().isEmpty()) {
            current += c;
        } else {
            species << current.trimmed();
            current.clear();
        }
    }
    if (!current.trimmed().isEmpty())
        species << current.trimmed();
    return species;
}

// A typed coefficient, as in "2H2O", is dropped: the balance sets it.
QString withoutCoefficient(const QString &species) {
    int i = 0;
    while (i < species.size() && (species.at(i).isDigit() || species.at(i).isSpace()))
        ++i;
    // "2" alone, or digits before something that isn't a formula, stay.
    if (i == 0 || i >= species.size())
        return species;
    return species.mid(i);
}

// ---- Exact fractions for balancing ----

struct Fraction {
    long long n = 0, d = 1;
    Fraction(long long numerator = 0, long long denominator = 1) : n(numerator), d(denominator) { reduce(); }
    void reduce() {
        if (d < 0) { n = -n; d = -d; }
        const long long g = std::gcd(std::llabs(n), d);
        if (g > 1) { n /= g; d /= g; }
    }
    bool zero() const { return n == 0; }
};
Fraction operator-(const Fraction &a, const Fraction &b) { return Fraction(a.n * b.d - b.n * a.d, a.d * b.d); }
Fraction operator*(const Fraction &a, const Fraction &b) { return Fraction(a.n * b.n, a.d * b.d); }
Fraction operator/(const Fraction &a, const Fraction &b) { return Fraction(a.n * b.d, a.d * b.n); }

// ---- Molecules ----

struct Atom {
    QString symbol;
    int charge = 0;
    bool aromatic = false;
    bool ghost = false;   // A lone pair, which shapes the molecule but isn't drawn.
    double x = 0, y = 0, z = 0;
};

struct Bond {
    int a, b;
    double order;
};

struct Molecule {
    std::vector<Atom> atoms;
    std::vector<Bond> bonds;
};

struct Known {
    const char *smiles;
    const char *name;
};

// Common substances, as SMILES: the formula each one has is worked out from
// the structure, so the first one listed for a formula is the one shown.
const std::vector<Known> &knownMolecules() {
    static const std::vector<Known> list = {
        {"[H][H]", N("Hydrogen")}, {"O=O", N("Oxygen")}, {"N#N", N("Nitrogen")}, {"ClCl", N("Chlorine")},
        {"FF", N("Fluorine")}, {"BrBr", N("Bromine")}, {"II", N("Iodine")}, {"O", N("Water")},
        {"OO", N("Hydrogen peroxide")}, {"O=C=O", N("Carbon dioxide")}, {"[C-]#[O+]", N("Carbon monoxide")},
        {"C", N("Methane")}, {"N", N("Ammonia")}, {"Cl", N("Hydrogen chloride")}, {"F", N("Hydrogen fluoride")},
        {"Br", N("Hydrogen bromide")}, {"S", N("Hydrogen sulfide")}, {"[O-][O+]=O", N("Ozone")},
        {"O=S=O", N("Sulfur dioxide")}, {"O=S(=O)=O", N("Sulfur trioxide")}, {"OS(=O)(=O)O", N("Sulfuric acid")},
        {"O[N+](=O)[O-]", N("Nitric acid")}, {"OP(=O)(O)O", N("Phosphoric acid")}, {"OC(=O)O", N("Carbonic acid")},
        {"[N]=O", N("Nitric oxide")}, {"[O-][N+]=O", N("Nitrogen dioxide")}, {"[N-]=[N+]=O", N("Nitrous oxide")},
        {"[Na+].[Cl-]", N("Sodium chloride")}, {"[K+].[Cl-]", N("Potassium chloride")},
        {"[Na+].[OH-]", N("Sodium hydroxide")}, {"[K+].[OH-]", N("Potassium hydroxide")},
        {"[OH-].[Ca+2].[OH-]", N("Calcium hydroxide")}, {"[Ca+2].[O-]C([O-])=O", N("Calcium carbonate")},
        {"[Na+].[O-]C([O-])=O.[Na+]", N("Sodium carbonate")}, {"[Na+].OC([O-])=O", N("Sodium bicarbonate")},
        {"[Ca+2].[O-2]", N("Calcium oxide")}, {"[Mg+2].[O-2]", N("Magnesium oxide")},
        {"[NH4+].[Cl-]", N("Ammonium chloride")}, {"[Na+].[O-][N+](=O)[O-]", N("Sodium nitrate")},
        {"[Ag+].[O-][N+](=O)[O-]", N("Silver nitrate")}, {"[Cu+2].[O-]S(=O)(=O)[O-]", N("Copper(II) sulfate")},
        {"[K+].[O-][Mn](=O)(=O)=O", N("Potassium permanganate")}, {"O=[Si]=O", N("Silicon dioxide")},
        {"CC", N("Ethane")}, {"C=C", N("Ethylene")}, {"C#C", N("Acetylene")}, {"CCC", N("Propane")},
        {"CCCC", N("Butane")}, {"CCCCCCCC", N("Octane")}, {"c1ccccc1", N("Benzene")},
        {"Cc1ccccc1", N("Toluene")}, {"c1ccc2ccccc2c1", N("Naphthalene")}, {"CCO", N("Ethanol")},
        {"CO", N("Methanol")}, {"CC(=O)O", N("Acetic acid")}, {"C=O", N("Formaldehyde")},
        {"CC(C)=O", N("Acetone")}, {"OCC1OC(O)C(O)C(O)C1O", N("Glucose")}, {"C#N", N("Hydrogen cyanide")},
        {"S=C=S", N("Carbon disulfide")}, {"ClC(Cl)(Cl)Cl", N("Carbon tetrachloride")},
        {"ClC(Cl)Cl", N("Chloroform")}, {"OCC(O)CO", N("Glycerol")}, {"NC(N)=O", N("Urea")},
        {"Oc1ccccc1", N("Phenol")}, {"P12P3P1P23", N("White phosphorus")}, {"S1SSSSSSS1", N("Sulfur")},
        {"CC(=O)Oc1ccccc1C(=O)O", N("Aspirin")}, {"Cn1cnc2c1c(=O)n(C)c(=O)n2C", N("Caffeine")},
        {"NCC(=O)O", N("Glycine")}, {"CCCCCC", N("Hexane")}, {"C1CCCCC1", N("Cyclohexane")},
        {"OC(=O)C=O", N("Glyoxylic acid")}, {"OC(=O)C(=O)O", N("Oxalic acid")},
    };
    return list;
}

int organicValence(const QString &symbol, double used) {
    static const QHash<QString, QList<int>> valences = {
        {"B", {3}}, {"C", {4}}, {"N", {3, 5}}, {"O", {2}}, {"P", {3, 5}}, {"S", {2, 4, 6}},
        {"F", {1}}, {"Cl", {1}}, {"Br", {1}}, {"I", {1}},
    };
    for (int v : valences.value(symbol)) {
        if (v >= used - 1e-9)
            return v;
    }
    return int(std::ceil(used));
}

// A subset of SMILES: atoms, [bracket atoms], bonds - = # :, branches,
// single-digit ring closures and dots. Hydrogens become atoms of their own.
bool parseSmiles(const QString &smiles, Molecule *molecule) {
    std::vector<int> explicitH;
    std::vector<bool> bracketed;
    std::vector<int> stack;
    QHash<int, std::pair<int, double>> rings;
    int previous = -1;
    double pendingOrder = 0;
    int i = 0;
    const auto addAtom = [&](const QString &symbol, bool aromatic, int charge, int hydrogens, bool bracket) {
        Atom atom;
        atom.symbol = symbol;
        atom.aromatic = aromatic;
        atom.charge = charge;
        molecule->atoms.push_back(atom);
        explicitH.push_back(hydrogens);
        bracketed.push_back(bracket);
        const int index = int(molecule->atoms.size()) - 1;
        if (previous >= 0) {
            double order = pendingOrder;
            if (order == 0)
                order = aromatic && molecule->atoms[previous].aromatic ? 1.5 : 1;
            molecule->bonds.push_back({previous, index, order});
        }
        pendingOrder = 0;
        previous = index;
    };
    while (i < smiles.size()) {
        const QChar c = smiles.at(i);
        if (c == QLatin1Char('(')) {
            stack.push_back(previous);
            ++i;
        } else if (c == QLatin1Char(')')) {
            if (stack.empty())
                return false;
            previous = stack.back();
            stack.pop_back();
            ++i;
        } else if (c == QLatin1Char('-')) {
            pendingOrder = 1; ++i;
        } else if (c == QLatin1Char('=')) {
            pendingOrder = 2; ++i;
        } else if (c == QLatin1Char('#')) {
            pendingOrder = 3; ++i;
        } else if (c == QLatin1Char(':')) {
            pendingOrder = 1.5; ++i;
        } else if (c == QLatin1Char('.')) {
            previous = -1; ++i;
        } else if (c.isDigit()) {
            const int digit = c.digitValue();
            if (rings.contains(digit)) {
                const auto open = rings.take(digit);
                double order = pendingOrder != 0 ? pendingOrder : open.second;
                if (order == 0)
                    order = molecule->atoms[open.first].aromatic && molecule->atoms[previous].aromatic ? 1.5 : 1;
                molecule->bonds.push_back({open.first, previous, order});
            } else {
                rings.insert(digit, {previous, pendingOrder});
            }
            pendingOrder = 0;
            ++i;
        } else if (c == QLatin1Char('[')) {
            const int close = smiles.indexOf(QLatin1Char(']'), i);
            if (close < 0)
                return false;
            static const QRegularExpression atomPattern(
                QStringLiteral("^([A-Z][a-z]?|[a-z])(H(\\d?))?([+-]+|[+-]\\d+)?$"));
            const QRegularExpressionMatch match = atomPattern.match(smiles.mid(i + 1, close - i - 1));
            if (!match.hasMatch())
                return false;
            QString symbol = match.captured(1);
            const bool aromatic = symbol.at(0).isLower();
            if (aromatic)
                symbol[0] = symbol.at(0).toUpper();
            int hydrogens = 0;
            if (!match.captured(2).isEmpty())
                hydrogens = match.captured(3).isEmpty() ? 1 : match.captured(3).toInt();
            int charge = 0;
            const QString chargePart = match.captured(4);
            if (!chargePart.isEmpty()) {
                const int sign = chargePart.at(0) == QLatin1Char('+') ? 1 : -1;
                bool numeric = false;
                const int size = chargePart.mid(1).toInt(&numeric);
                charge = sign * (numeric ? size : int(chargePart.size()));
            }
            addAtom(symbol, aromatic, charge, hydrogens, true);
            i = close + 1;
        } else {
            QString symbol = c;
            if (i + 1 < smiles.size() && (smiles.mid(i, 2) == QLatin1String("Cl")
                                          || smiles.mid(i, 2) == QLatin1String("Br")))
                symbol = smiles.mid(i, 2);
            const bool aromatic = symbol.at(0).isLower();
            if (aromatic)
                symbol = symbol.toUpper();
            addAtom(symbol, aromatic, 0, 0, false);
            i += symbol.size();
        }
    }
    if (!rings.isEmpty() || !stack.empty())
        return false;

    // Implicit hydrogens fill each plain atom up to its usual valence.
    const int heavy = int(molecule->atoms.size());
    for (int a = 0; a < heavy; ++a) {
        int hydrogens = explicitH[a];
        if (!bracketed[a]) {
            double used = 0;
            for (const Bond &bond : molecule->bonds) {
                if (bond.a == a || bond.b == a)
                    used += bond.order == 1.5 ? 1 : bond.order;
            }
            if (molecule->atoms[a].aromatic)
                used += 1;
            hydrogens = std::max(0, organicValence(molecule->atoms[a].symbol, used) - int(std::round(used)));
        }
        for (int h = 0; h < hydrogens; ++h) {
            Atom atom;
            atom.symbol = QStringLiteral("H");
            molecule->atoms.push_back(atom);
            molecule->bonds.push_back({a, int(molecule->atoms.size()) - 1, 1});
        }
    }
    return true;
}

Chemistry::Counts countsOf(const Molecule &molecule) {
    Chemistry::Counts counts;
    int charge = 0;
    for (const Atom &atom : molecule.atoms) {
        counts[atom.symbol] += 1;
        charge += atom.charge;
    }
    if (charge != 0)
        counts.insert(QStringLiteral("+"), charge);
    return counts;
}

// Hill formula of each known molecule, with its index, built once.
const QHash<QString, int> &knownByFormula() {
    static const QHash<QString, int> map = [] {
        QHash<QString, int> result;
        const auto &list = knownMolecules();
        for (int i = 0; i < int(list.size()); ++i) {
            Molecule molecule;
            if (!parseSmiles(QString::fromLatin1(list[i].smiles), &molecule))
                continue;
            Chemistry::Counts counts = countsOf(molecule);
            counts.remove(QStringLiteral("+"));
            const QString key = Chemistry::hillFormula(counts);
            if (!result.contains(key))
                result.insert(key, i);
        }
        return result;
    }();
    return map;
}

// A guess at the bonds when the substance isn't a known one: a backbone of
// the heavier atoms, hydrogens on the free bonds (on oxygen and nitrogen
// first, as in acids), then double bonds and rings for what's left.
Molecule guessMolecule(const Chemistry::Counts &counts) {
    Molecule molecule;
    std::vector<int> heavy, hydrogens;
    for (auto it = counts.begin(); it != counts.end(); ++it) {
        if (it.key() == QLatin1String("+"))
            continue;
        for (int i = 0; i < it.value(); ++i) {
            Atom atom;
            atom.symbol = it.key();
            molecule.atoms.push_back(atom);
            (it.key() == QLatin1String("H") ? hydrogens : heavy).push_back(int(molecule.atoms.size()) - 1);
        }
    }
    std::vector<int> free(molecule.atoms.size());
    const auto oxygenCount = counts.value(QStringLiteral("O"));
    for (int i = 0; i < int(molecule.atoms.size()); ++i) {
        const QString &symbol = molecule.atoms[i].symbol;
        free[i] = oxygenCount >= 3 && (symbol == QLatin1String("S") || symbol == QLatin1String("P")
                                       || symbol == QLatin1String("Cl") || symbol == QLatin1String("N"))
            ? largestValence(symbol) : usualValence(symbol);
        if (symbol == QLatin1String("N") && oxygenCount >= 3)
            free[i] = 4;
    }
    std::stable_sort(heavy.begin(), heavy.end(), [&](int a, int b) { return free[a] > free[b]; });

    const auto bondAtoms = [&](int a, int b) {
        for (Bond &bond : molecule.bonds) {
            if ((bond.a == a && bond.b == b) || (bond.a == b && bond.b == a)) {
                bond.order += 1;
                --free[a];
                --free[b];
                return;
            }
        }
        molecule.bonds.push_back({a, b, 1});
        --free[a];
        --free[b];
    };

    std::vector<int> placed;
    for (int atom : heavy) {
        if (placed.empty()) {
            placed.push_back(atom);
            continue;
        }
        int parent = -1;
        if (molecule.atoms[atom].symbol == QLatin1String("C")) {
            for (auto it = placed.rbegin(); it != placed.rend(); ++it) {
                if (molecule.atoms[*it].symbol == QLatin1String("C") && free[*it] > 0) {
                    parent = *it;
                    break;
                }
            }
        }
        if (parent < 0) {
            for (int candidate : placed) {
                if (free[candidate] > 0 && (parent < 0 || free[candidate] > free[parent]))
                    parent = candidate;
            }
        }
        if (parent >= 0 && free[atom] > 0)
            bondAtoms(parent, atom);
        placed.push_back(atom);
    }

    size_t next = 0;
    for (int atom : heavy) {
        const QString &symbol = molecule.atoms[atom].symbol;
        if ((symbol == QLatin1String("O") || symbol == QLatin1String("N")) && free[atom] > 0
            && next < hydrogens.size() && heavy.size() > 1)
            bondAtoms(atom, hydrogens[next++]);
    }
    while (next < hydrogens.size()) {
        int target = -1;
        for (int atom : heavy) {
            if (free[atom] > 0 && (target < 0 || free[atom] > free[target]))
                target = atom;
        }
        if (target < 0)
            break;
        bondAtoms(target, hydrogens[next++]);
    }
    // Hydrogens left over pair up, as in H2.
    while (next + 1 < hydrogens.size()) {
        bondAtoms(hydrogens[next], hydrogens[next + 1]);
        next += 2;
    }
    if (next < hydrogens.size() && !heavy.empty())
        bondAtoms(heavy.front(), hydrogens[next]);

    // Raise bond orders where both ends still have room, then close rings.
    for (bool changed = true; changed;) {
        changed = false;
        Bond *best = nullptr;
        for (Bond &bond : molecule.bonds) {
            if (bond.order < 3 && free[bond.a] > 0 && free[bond.b] > 0
                && (!best || std::min(free[bond.a], free[bond.b]) > std::min(free[best->a], free[best->b])))
                best = &bond;
        }
        if (best) {
            best->order += 1;
            --free[best->a];
            --free[best->b];
            changed = true;
        }
    }
    for (int a : heavy) {
        for (int b : heavy) {
            if (a < b && free[a] > 0 && free[b] > 0)
                bondAtoms(a, b);
        }
    }
    return molecule;
}

// Lays the molecule out in 3D. Bonds are springs; around each atom its
// bonds and lone pairs push each other apart, as electron pairs do, which
// gives the shapes VSEPR predicts: linear CO2, bent water, tetrahedral
// methane. Ghost atoms stand in for the lone pairs.
void layOut(Molecule &molecule) {
    const int real = int(molecule.atoms.size());
    std::vector<std::vector<int>> neighbours(real);
    std::vector<double> bondSum(real, 0);
    for (const Bond &bond : molecule.bonds) {
        neighbours[bond.a].push_back(bond.b);
        neighbours[bond.b].push_back(bond.a);
        bondSum[bond.a] += bond.order == 1.5 ? 1.5 : bond.order;
        bondSum[bond.b] += bond.order == 1.5 ? 1.5 : bond.order;
    }
    for (int i = 0; i < real; ++i) {
        const int ve = valenceElectrons(atomicNumber(molecule.atoms[i].symbol));
        if (ve < 4 || ve == 8 || neighbours[i].size() < 2)
            continue;
        const int lonePairs = std::clamp(int(std::floor((ve - molecule.atoms[i].charge - bondSum[i]) / 2 + 1e-9)), 0, 3);
        for (int k = 0; k < lonePairs; ++k) {
            Atom ghost;
            ghost.symbol = QStringLiteral("·");
            ghost.ghost = true;
            molecule.atoms.push_back(ghost);
            molecule.bonds.push_back({i, int(molecule.atoms.size()) - 1, 0});
            neighbours[i].push_back(int(molecule.atoms.size()) - 1);
        }
    }

    const int n = int(molecule.atoms.size());
    std::vector<std::vector<bool>> bonded(n, std::vector<bool>(n, false));
    for (const Bond &bond : molecule.bonds)
        bonded[bond.a][bond.b] = bonded[bond.b][bond.a] = true;
    // Two atoms on the same centre are spaced by the angle forces alone.
    for (int c = 0; c < real; ++c) {
        for (int p : neighbours[c]) {
            for (int q : neighbours[c])
                bonded[p][q] = true;
        }
    }

    // Spread the start along a helix, which never puts two atoms together.
    for (int i = 0; i < n; ++i) {
        molecule.atoms[i].x = std::cos(i * 2.4) * (1 + i * 0.15);
        molecule.atoms[i].y = std::sin(i * 2.4) * (1 + i * 0.15);
        molecule.atoms[i].z = (i % 5) * 0.4 - 0.8 + std::sin(i * 1.3) * 0.3;
    }
    const auto restLength = [&](const Bond &bond) {
        if (molecule.atoms[bond.b].ghost || molecule.atoms[bond.a].ghost)
            return 0.55;
        const double base = covalentRadius(molecule.atoms[bond.a].symbol) + covalentRadius(molecule.atoms[bond.b].symbol);
        // Ions held together only by charge sit a little further apart.
        return base * (bond.order >= 3 ? 0.78 : bond.order >= 2 ? 0.87 : bond.order == 1.5 ? 0.92 : 1.0);
    };

    std::vector<double> fx(n), fy(n), fz(n);
    const int steps = 1800;
    for (int step = 0; step < steps; ++step) {
        std::fill(fx.begin(), fx.end(), 0);
        std::fill(fy.begin(), fy.end(), 0);
        std::fill(fz.begin(), fz.end(), 0);
        for (const Bond &bond : molecule.bonds) {
            Atom &a = molecule.atoms[bond.a], &b = molecule.atoms[bond.b];
            const double dx = b.x - a.x, dy = b.y - a.y, dz = b.z - a.z;
            const double d = std::max(1e-6, std::sqrt(dx * dx + dy * dy + dz * dz));
            const double pull = (d - restLength(bond)) * 0.8;
            fx[bond.a] += pull * dx / d; fy[bond.a] += pull * dy / d; fz[bond.a] += pull * dz / d;
            fx[bond.b] -= pull * dx / d; fy[bond.b] -= pull * dy / d; fz[bond.b] -= pull * dz / d;
        }
        // Bonds and lone pairs around one atom repel each other's ends.
        for (int c = 0; c < real; ++c) {
            const auto &around = neighbours[c];
            for (size_t p = 0; p < around.size(); ++p) {
                for (size_t q = p + 1; q < around.size(); ++q) {
                    Atom &a = molecule.atoms[around[p]], &b = molecule.atoms[around[q]];
                    const Atom &centre = molecule.atoms[c];
                    double ax = a.x - centre.x, ay = a.y - centre.y, az = a.z - centre.z;
                    double bx = b.x - centre.x, by = b.y - centre.y, bz = b.z - centre.z;
                    const double la = std::max(1e-6, std::sqrt(ax * ax + ay * ay + az * az));
                    const double lb = std::max(1e-6, std::sqrt(bx * bx + by * by + bz * bz));
                    ax /= la; ay /= la; az /= la; bx /= lb; by /= lb; bz /= lb;
                    const double dx = ax - bx, dy = ay - by, dz = az - bz;
                    const double d2 = std::max(0.1, dx * dx + dy * dy + dz * dz);
                    const double push = (a.ghost || b.ghost ? 0.3 : 0.25) / d2;
                    // Only sideways, around the centre: the bond springs
                    // alone set the lengths.
                    double px = push * dx, py = push * dy, pz = push * dz;
                    double along = px * ax + py * ay + pz * az;
                    fx[around[p]] += px - along * ax; fy[around[p]] += py - along * ay; fz[around[p]] += pz - along * az;
                    px = -px; py = -py; pz = -pz;
                    along = px * bx + py * by + pz * bz;
                    fx[around[q]] += px - along * bx; fy[around[q]] += py - along * by; fz[around[q]] += pz - along * bz;
                }
            }
        }
        // Atoms not bonded to each other keep their distance.
        for (int a = 0; a < n; ++a) {
            for (int b = a + 1; b < n; ++b) {
                if (bonded[a][b])
                    continue;
                const double dx = molecule.atoms[b].x - molecule.atoms[a].x;
                const double dy = molecule.atoms[b].y - molecule.atoms[a].y;
                const double dz = molecule.atoms[b].z - molecule.atoms[a].z;
                const double d2 = std::max(0.05, dx * dx + dy * dy + dz * dz);
                if (d2 > 16)
                    continue;
                const double push = (molecule.atoms[a].ghost || molecule.atoms[b].ghost ? 0.02 : 0.12) / d2;
                const double d = std::sqrt(d2);
                fx[a] -= push * dx / d; fy[a] -= push * dy / d; fz[a] -= push * dz / d;
                fx[b] += push * dx / d; fy[b] += push * dy / d; fz[b] += push * dz / d;
            }
        }
        // Separate ions drift together into one cluster.
        for (int a = 0; a < n; ++a) {
            fx[a] -= molecule.atoms[a].x * 0.004;
            fy[a] -= molecule.atoms[a].y * 0.004;
            fz[a] -= molecule.atoms[a].z * 0.004;
        }
        const double rate = 0.35 * (1.0 - 0.7 * step / steps);
        for (int a = 0; a < n; ++a) {
            const double size = std::sqrt(fx[a] * fx[a] + fy[a] * fy[a] + fz[a] * fz[a]);
            const double limit = size > 0.3 ? 0.3 / size : 1;
            molecule.atoms[a].x += fx[a] * rate * limit;
            molecule.atoms[a].y += fy[a] * rate * limit;
            molecule.atoms[a].z += fz[a] * rate * limit;
        }
    }

    double cx = 0, cy = 0, cz = 0;
    for (int a = 0; a < real; ++a) {
        cx += molecule.atoms[a].x; cy += molecule.atoms[a].y; cz += molecule.atoms[a].z;
    }
    if (real > 0) {
        cx /= real; cy /= real; cz /= real;
    }
    for (Atom &atom : molecule.atoms) {
        atom.x -= cx; atom.y -= cy; atom.z -= cz;
    }
}

QVariantList v3(double x, double y, double z) { return {x, y, z}; }

QVariantList moleculeScene(const Molecule &molecule) {
    QVariantList items;
    for (const Atom &atom : molecule.atoms) {
        if (atom.ghost)
            continue;
        const double r = atom.symbol == QLatin1String("H") ? 0.25 : 0.22 + 0.22 * covalentRadius(atom.symbol);
        items << QVariantMap{{"type", "sphere"}, {"center", v3(atom.x, atom.y, atom.z)}, {"radius", r},
                             {"color", elementColor(atom.symbol)}};
        if (atom.symbol != QLatin1String("H") && atom.symbol != QLatin1String("C"))
            items << QVariantMap{{"type", "label"}, {"at", v3(atom.x, atom.y + r + 0.22, atom.z)},
                                 {"text", atom.symbol + chargeText(atom.charge)}};
        else if (atom.charge != 0)
            items << QVariantMap{{"type", "label"}, {"at", v3(atom.x, atom.y + r + 0.22, atom.z)},
                                 {"text", chargeText(atom.charge)}};
    }
    for (const Bond &bond : molecule.bonds) {
        const Atom &a = molecule.atoms[bond.a], &b = molecule.atoms[bond.b];
        if (a.ghost || b.ghost || bond.order <= 0)
            continue;
        const double dx = b.x - a.x, dy = b.y - a.y, dz = b.z - a.z;
        const double d = std::sqrt(dx * dx + dy * dy + dz * dz);
        if (d < 1e-6)
            continue;
        // Bonds between ions are drawn faint: they're attraction, not sharing.
        const bool ionic = a.charge != 0 && b.charge != 0 && a.charge * b.charge < 0
            && valenceElectrons(atomicNumber(a.symbol)) != 4;
        // An offset at right angles to the bond for double and triple bonds.
        double ox = -dy, oy = dx, oz = 0;
        if (std::sqrt(ox * ox + oy * oy) < 1e-6 * d) { ox = 0; oy = -dz; oz = dy; }
        const double ol = std::sqrt(ox * ox + oy * oy + oz * oz);
        ox /= ol; oy /= ol; oz /= ol;
        const int lines = bond.order >= 3 ? 3 : bond.order >= 2 ? 2 : 1;
        const double gap = 0.11;
        for (int k = 0; k < lines; ++k) {
            const double shift = (k - (lines - 1) / 2.0) * gap;
            const double radius = lines == 1 ? 0.085 : 0.05;
            const QVariantList from = v3(a.x + ox * shift, a.y + oy * shift, a.z + oz * shift);
            const QVariantList middle = v3((a.x + b.x) / 2 + ox * shift, (a.y + b.y) / 2 + oy * shift,
                                           (a.z + b.z) / 2 + oz * shift);
            const QVariantList to = v3(b.x + ox * shift, b.y + oy * shift, b.z + oz * shift);
            const double alpha = ionic ? 0.3 : 1;
            items << QVariantMap{{"type", "cylinder"}, {"from", from}, {"to", middle}, {"radius", radius},
                                 {"color", elementColor(a.symbol)}, {"alpha", alpha}, {"segments", 10}};
            items << QVariantMap{{"type", "cylinder"}, {"from", middle}, {"to", to}, {"radius", radius},
                                 {"color", elementColor(b.symbol)}, {"alpha", alpha}, {"segments", 10}};
        }
        if (bond.order == 1.5) {
            const double shift = gap * 1.4;
            items << QVariantMap{{"type", "line"},
                                 {"from", v3(a.x + ox * shift, a.y + oy * shift, a.z + oz * shift)},
                                 {"to", v3(b.x + ox * shift, b.y + oy * shift, b.z + oz * shift)},
                                 {"dashed", true}, {"width", 1.2}};
        }
    }
    return items;
}


// ---- The periodic table ----

const char *const elementNames[118] = {
    N("Hydrogen"), N("Helium"), N("Lithium"), N("Beryllium"), N("Boron"), N("Carbon"),
    N("Nitrogen"), N("Oxygen"), N("Fluorine"), N("Neon"), N("Sodium"), N("Magnesium"),
    N("Aluminium"), N("Silicon"), N("Phosphorus"), N("Sulfur"), N("Chlorine"), N("Argon"),
    N("Potassium"), N("Calcium"), N("Scandium"), N("Titanium"), N("Vanadium"), N("Chromium"),
    N("Manganese"), N("Iron"), N("Cobalt"), N("Nickel"), N("Copper"), N("Zinc"),
    N("Gallium"), N("Germanium"), N("Arsenic"), N("Selenium"), N("Bromine"), N("Krypton"),
    N("Rubidium"), N("Strontium"), N("Yttrium"), N("Zirconium"), N("Niobium"), N("Molybdenum"),
    N("Technetium"), N("Ruthenium"), N("Rhodium"), N("Palladium"), N("Silver"), N("Cadmium"),
    N("Indium"), N("Tin"), N("Antimony"), N("Tellurium"), N("Iodine"), N("Xenon"),
    N("Caesium"), N("Barium"), N("Lanthanum"), N("Cerium"), N("Praseodymium"), N("Neodymium"),
    N("Promethium"), N("Samarium"), N("Europium"), N("Gadolinium"), N("Terbium"), N("Dysprosium"),
    N("Holmium"), N("Erbium"), N("Thulium"), N("Ytterbium"), N("Lutetium"), N("Hafnium"),
    N("Tantalum"), N("Tungsten"), N("Rhenium"), N("Osmium"), N("Iridium"), N("Platinum"),
    N("Gold"), N("Mercury"), N("Thallium"), N("Lead"), N("Bismuth"), N("Polonium"),
    N("Astatine"), N("Radon"), N("Francium"), N("Radium"), N("Actinium"), N("Thorium"),
    N("Protactinium"), N("Uranium"), N("Neptunium"), N("Plutonium"), N("Americium"), N("Curium"),
    N("Berkelium"), N("Californium"), N("Einsteinium"), N("Fermium"), N("Mendelevium"), N("Nobelium"),
    N("Lawrencium"), N("Rutherfordium"), N("Dubnium"), N("Seaborgium"), N("Bohrium"), N("Hassium"),
    N("Meitnerium"), N("Darmstadtium"), N("Roentgenium"), N("Copernicium"), N("Nihonium"), N("Flerovium"),
    N("Moscovium"), N("Livermorium"), N("Tennessine"), N("Oganesson")
};

enum class Category { Alkali, AlkalineEarth, Transition, PostTransition, Metalloid, Nonmetal, Halogen, Noble,
                      Lanthanide, Actinide };

Category categoryOf(int z) {
    static const QList<int> alkali = {3, 11, 19, 37, 55, 87}, earth = {4, 12, 20, 38, 56, 88};
    static const QList<int> metalloid = {5, 14, 32, 33, 51, 52};
    static const QList<int> nonmetal = {1, 6, 7, 8, 15, 16, 34}, halogen = {9, 17, 35, 53, 85, 117};
    static const QList<int> noble = {2, 10, 18, 36, 54, 86, 118};
    static const QList<int> post = {13, 31, 49, 50, 81, 82, 83, 84, 113, 114, 115, 116};
    if (alkali.contains(z)) return Category::Alkali;
    if (earth.contains(z)) return Category::AlkalineEarth;
    if (metalloid.contains(z)) return Category::Metalloid;
    if (nonmetal.contains(z)) return Category::Nonmetal;
    if (halogen.contains(z)) return Category::Halogen;
    if (noble.contains(z)) return Category::Noble;
    if (post.contains(z)) return Category::PostTransition;
    if (z >= 57 && z <= 71) return Category::Lanthanide;
    if (z >= 89 && z <= 103) return Category::Actinide;
    return Category::Transition;
}

const char *categoryName(Category category) {
    switch (category) {
    case Category::Alkali: return N("Alkali metal");
    case Category::AlkalineEarth: return N("Alkaline earth metal");
    case Category::Transition: return N("Transition metal");
    case Category::PostTransition: return N("Post-transition metal");
    case Category::Metalloid: return N("Metalloid");
    case Category::Nonmetal: return N("Nonmetal");
    case Category::Halogen: return N("Halogen");
    case Category::Noble: return N("Noble gas");
    case Category::Lanthanide: return N("Lanthanide");
    case Category::Actinide: return N("Actinide");
    }
    return "";
}

QString categoryColor(Category category) {
    switch (category) {
    case Category::Alkali: return QStringLiteral("#e5737f");
    case Category::AlkalineEarth: return QStringLiteral("#e0a36c");
    case Category::Transition: return QStringLiteral("#d6c26b");
    case Category::PostTransition: return QStringLiteral("#8fbf8a");
    case Category::Metalloid: return QStringLiteral("#6fc2b4");
    case Category::Nonmetal: return QStringLiteral("#6fa8dc");
    case Category::Halogen: return QStringLiteral("#8b8fe8");
    case Category::Noble: return QStringLiteral("#c792ea");
    case Category::Lanthanide: return QStringLiteral("#d98cb3");
    case Category::Actinide: return QStringLiteral("#b98ad9");
    }
    return QStringLiteral("#999999");
}

// Period, group (0 for the f-block) and where it sits in the drawn table:
// the lanthanides and actinides from cerium and thorium on go in two rows
// underneath, as in the usual 18-column layout.
void place(int z, int *period, int *group, int *row, int *column) {
    static const int ends[] = {2, 10, 18, 36, 54, 86, 118};
    int p = 0;
    while (z > ends[p])
        ++p;
    const int start = p == 0 ? 1 : ends[p - 1] + 1;
    const int index = z - start;
    *period = p + 1;
    int g;
    if (p == 0)
        g = z == 1 ? 1 : 18;
    else if (p <= 2)
        g = index < 2 ? index + 1 : index + 11;
    else if (p <= 4)
        g = index + 1;
    else if (index < 2)
        g = index + 1;
    else if (index <= 16)
        g = index == 2 ? 3 : 0;
    else
        g = index - 13;
    *group = g;
    if (g == 0) {
        *row = p == 5 ? 8 : 9;
        *column = index;  // Ce under the fourth column, just right of La.
    } else {
        *row = p;
        *column = g - 1;
    }
}

struct Subshell {
    int n, l, electrons;
};

// Electrons filled in Madelung order, with the well-known exceptions where
// a half-full or full d or f shell wins.
std::vector<Subshell> configuration(int z) {
    std::vector<std::pair<int, int>> order;
    // By n + l, and by n where that is equal: 1s 2s 2p 3s 3p 4s 3d 4p…
    for (int sum = 1; sum <= 8; ++sum) {
        for (int n = 1; n <= sum; ++n) {
            const int l = sum - n;
            if (l < n && l <= 3)
                order.push_back({n, l});
        }
    }
    std::vector<Subshell> shells;
    int left = z;
    for (const auto &[n, l] : order) {
        if (left <= 0)
            break;
        const int take = std::min(left, 2 * (2 * l + 1));
        shells.push_back({n, l, take});
        left -= take;
    }
    struct Move { int z, fromN, fromL, toN, toL, count; };
    static const Move moves[] = {
        {24, 4, 0, 3, 2, 1}, {29, 4, 0, 3, 2, 1}, {41, 5, 0, 4, 2, 1}, {42, 5, 0, 4, 2, 1}, {44, 5, 0, 4, 2, 1},
        {45, 5, 0, 4, 2, 1}, {46, 5, 0, 4, 2, 2}, {47, 5, 0, 4, 2, 1}, {78, 6, 0, 5, 2, 1}, {79, 6, 0, 5, 2, 1},
        {57, 4, 3, 5, 2, 1}, {58, 4, 3, 5, 2, 1}, {64, 4, 3, 5, 2, 1}, {89, 5, 3, 6, 2, 1}, {90, 5, 3, 6, 2, 2},
        {91, 5, 3, 6, 2, 1}, {92, 5, 3, 6, 2, 1}, {93, 5, 3, 6, 2, 1}, {96, 5, 3, 6, 2, 1},
    };
    for (const Move &move : moves) {
        if (move.z != z)
            continue;
        auto from = std::find_if(shells.begin(), shells.end(),
                                 [&](const Subshell &s) { return s.n == move.fromN && s.l == move.fromL; });
        if (from == shells.end())
            continue;
        from->electrons -= move.count;
        auto to = std::find_if(shells.begin(), shells.end(),
                               [&](const Subshell &s) { return s.n == move.toN && s.l == move.toL; });
        if (to == shells.end())
            shells.push_back({move.toN, move.toL, move.count});
        else
            to->electrons += move.count;
        if (from->electrons == 0)
            shells.erase(std::find_if(shells.begin(), shells.end(),
                                      [&](const Subshell &s) { return s.n == move.fromN && s.l == move.fromL; }));
    }
    std::sort(shells.begin(), shells.end(), [](const Subshell &a, const Subshell &b) {
        return a.n != b.n ? a.n < b.n : a.l < b.l;
    });
    return shells;
}

QString configurationText(int z) {
    static const int cores[] = {86, 54, 36, 18, 10, 2};
    static const char *coreNames[] = {"[Rn]", "[Xe]", "[Kr]", "[Ar]", "[Ne]", "[He]"};
    static const QString superscripts = QStringLiteral("⁰¹²³⁴⁵⁶⁷⁸⁹");
    static const char letters[] = {'s', 'p', 'd', 'f'};
    // Written after the noble gas before it: iron is [Ar] 3d⁶ 4s².
    int core = 0;
    QString text;
    for (int i = 0; i < 6; ++i) {
        if (z > cores[i]) {
            core = cores[i];
            text = QString::fromLatin1(coreNames[i]);
            break;
        }
    }
    const std::vector<Subshell> inner = configuration(core);
    for (const Subshell &shell : configuration(z)) {
        int already = 0;
        for (const Subshell &c : inner) {
            if (c.n == shell.n && c.l == shell.l)
                already = c.electrons;
        }
        if (shell.electrons == already)
            continue;
        QString count;
        for (const QChar c : QString::number(shell.electrons))
            count += superscripts.at(c.digitValue());
        if (!text.isEmpty())
            text += QLatin1Char(' ');
        text += QString::number(shell.n) + QLatin1Char(letters[shell.l]) + count;
    }
    return text;
}

QVariantList shellCounts(int z) {
    std::vector<int> counts;
    for (const Subshell &shell : configuration(z)) {
        if (int(counts.size()) < shell.n)
            counts.resize(shell.n, 0);
        counts[shell.n - 1] += shell.electrons;
    }
    QVariantList list;
    for (int count : counts)
        list << count;
    return list;
}

// A Bohr model: the nucleus and each shell as a tilted ring, electrons
// going round it, inner ones faster.
QVariantList atomScene(int z, double phase) {
    QVariantList items;
    const QVariantList shells = shellCounts(z);
    const QString colour = categoryColor(categoryOf(z));
    const double nucleus = 0.35 + 0.02 * std::cbrt(double(z)) * 4;
    items << QVariantMap{{"type", "sphere"}, {"center", v3(0, 0, 0)}, {"radius", nucleus}, {"color", colour}};
    for (int k = 0; k < shells.size(); ++k) {
        const double radius = nucleus + 0.55 * (k + 1);
        const double tilt = (k * 37 % 90 - 40) * pi / 180, turn = k * 1.1;
        const auto at = [&](double a) {
            const double x = radius * std::cos(a), z0 = radius * std::sin(a);
            // Tilt the ring about x, then turn it about y.
            const double y = -z0 * std::sin(tilt), zt = z0 * std::cos(tilt);
            return v3(x * std::cos(turn) + zt * std::sin(turn), y, -x * std::sin(turn) + zt * std::cos(turn));
        };
        const int steps = 48;
        for (int i = 0; i < steps; ++i)
            items << QVariantMap{{"type", "line"}, {"from", at(2 * pi * i / steps)}, {"to", at(2 * pi * (i + 1) / steps)},
                                 {"color", "#8a92a0"}, {"width", 1.0}};
        const int count = shells[k].toInt();
        for (int e = 0; e < count; ++e) {
            const double a = 2 * pi * e / count + 2 * pi * phase / (k + 1);
            items << QVariantMap{{"type", "sphere"}, {"center", at(a)}, {"radius", 0.07}, {"color", "#7fb6ff"},
                                 {"detail", 4}};
        }
    }
    return items;
}

// Splits a reaction at its arrow: "A + B = C" into {"A + B", "C"}.
bool splitReaction(const QString &text, QString *left, QString *right) {
    static const QRegularExpression arrow(QStringLiteral("<=>|<->|⇌|⟶|→|⇒|->|=>|="));
    const QRegularExpressionMatch match = arrow.match(text);
    if (!match.hasMatch())
        return false;
    *left = text.left(match.capturedStart());
    *right = text.mid(match.capturedEnd());
    return true;
}

struct Species {
    QString typed;
    Chemistry::Counts counts;
    int side;
};

bool readReaction(const QString &text, std::vector<Species> *species, QString *error) {
    QString left, right;
    if (!splitReaction(text, &left, &right))
        return false;
    for (int side = 0; side < 2; ++side) {
        const QStringList parts = splitSide(side == 0 ? left : right);
        if (parts.isEmpty()) {
            *error = side == 0 ? tr(N("Nothing before the arrow")) : tr(N("Nothing after the arrow"));
            return true;
        }
        for (const QString &part : parts) {
            Species item;
            item.typed = normalizeFormula(withoutCoefficient(part));
            item.side = side;
            QString partError;
            if (!Chemistry::parseFormula(item.typed, &item.counts, &partError)) {
                *error = QStringLiteral("%1: %2").arg(part.trimmed(), partError);
                return true;
            }
            species->push_back(item);
        }
    }
    return true;
}
}

Chemistry::Chemistry(QObject *parent) : QObject(parent) {}

bool Chemistry::parseFormula(const QString &text, Counts *counts, QString *error) {
    counts->clear();
    const QString normalized = normalizeFormula(text);
    if (normalized.isEmpty()) {
        *error = tr(N("Enter a formula"));
        return false;
    }
    FormulaParser parser(normalized);
    return parser.parse(counts, error);
}

double Chemistry::molarMass(const Counts &counts) {
    double mass = 0;
    for (auto it = counts.begin(); it != counts.end(); ++it) {
        if (it.key() != QLatin1String("+"))
            mass += atomicMass(it.key()) * it.value();
    }
    return mass;
}

QString Chemistry::hillFormula(const Counts &counts) {
    QStringList order;
    const bool carbon = counts.contains(QStringLiteral("C"));
    if (carbon) {
        order << QStringLiteral("C");
        if (counts.contains(QStringLiteral("H")))
            order << QStringLiteral("H");
    }
    for (auto it = counts.begin(); it != counts.end(); ++it) {
        if (it.key() == QLatin1String("+") || order.contains(it.key()))
            continue;
        order << it.key();
    }
    if (!carbon)
        std::sort(order.begin(), order.end());
    QString text;
    for (const QString &symbol : order) {
        text += symbol;
        if (counts.value(symbol) != 1)
            text += QString::number(counts.value(symbol));
    }
    return text;
}

QString Chemistry::prettyFormula(const QString &text) {
    static const QString sub = QStringLiteral("₀₁₂₃₄₅₆₇₈₉");
    const QString plain = normalizeFormula(text);
    QString out;
    int charge = 0;
    QString body = plain;
    const int caret = plain.indexOf(QLatin1Char('^'));
    if (caret >= 0) {
        Counts counts;
        QString error;
        FormulaParser parser(plain);
        if (parser.parse(&counts, &error))
            charge = counts.value(QStringLiteral("+"));
        body = plain.left(caret);
    } else {
        while (body.endsWith(QLatin1Char('+')) || body.endsWith(QLatin1Char('-'))) {
            charge += body.endsWith(QLatin1Char('+')) ? 1 : -1;
            body.chop(1);
        }
    }
    // Digits after an element or a bracket are counts; digits at the start
    // or after a dot multiply the whole part.
    bool counting = false;
    for (int i = 0; i < body.size(); ++i) {
        const QChar c = body.at(i);
        if (c.isDigit() && (counting || (i > 0 && (body.at(i - 1).isLetter() || body.at(i - 1) == QLatin1Char(')')
                                                   || body.at(i - 1) == QLatin1Char(']'))))) {
            out += sub.at(c.digitValue());
            counting = true;
            continue;
        }
        counting = false;
        out += c == QLatin1Char('*') ? QStringLiteral("·") : QString(c);
    }
    return out + chargeText(charge);
}

std::vector<long long> Chemistry::balance(const std::vector<Counts> &reactants,
                                          const std::vector<Counts> &products, QString *error) {
    std::vector<Counts> all = reactants;
    all.insert(all.end(), products.begin(), products.end());
    const int columns = int(all.size());
    QStringList rows;
    for (const Counts &counts : all) {
        for (auto it = counts.begin(); it != counts.end(); ++it) {
            if (!rows.contains(it.key()))
                rows << it.key();
        }
    }
    for (const QString &row : rows) {
        bool left = false, right = false;
        for (int c = 0; c < columns; ++c) {
            if (all[c].value(row) == 0)
                continue;
            (c < int(reactants.size()) ? left : right) = true;
        }
        if (row != QLatin1String("+") && left != right) {
            *error = left ? QCoreApplication::translate("Chemistry", "%1 is only on the left").arg(row)
                          : QCoreApplication::translate("Chemistry", "%1 is only on the right").arg(row);
            return {};
        }
    }

    std::vector<std::vector<Fraction>> matrix(rows.size(), std::vector<Fraction>(columns));
    for (int r = 0; r < rows.size(); ++r) {
        for (int c = 0; c < columns; ++c) {
            const long long sign = c < int(reactants.size()) ? 1 : -1;
            matrix[r][c] = Fraction(sign * all[c].value(rows[r]));
        }
    }
    // Reduced row echelon form; the coefficients are its null space.
    std::vector<int> pivotColumns;
    int pivotRow = 0;
    for (int c = 0; c < columns && pivotRow < int(matrix.size()); ++c) {
        int found = -1;
        for (int r = pivotRow; r < int(matrix.size()); ++r) {
            if (!matrix[r][c].zero()) { found = r; break; }
        }
        if (found < 0)
            continue;
        std::swap(matrix[pivotRow], matrix[found]);
        const Fraction lead = matrix[pivotRow][c];
        for (Fraction &value : matrix[pivotRow])
            value = value / lead;
        for (int r = 0; r < int(matrix.size()); ++r) {
            if (r == pivotRow || matrix[r][c].zero())
                continue;
            const Fraction factor = matrix[r][c];
            for (int k = 0; k < columns; ++k)
                matrix[r][k] = matrix[r][k] - factor * matrix[pivotRow][k];
        }
        pivotColumns.push_back(c);
        ++pivotRow;
    }
    const int freeCount = columns - int(pivotColumns.size());
    if (freeCount == 0) {
        *error = tr(N("This reaction can't be balanced"));
        return {};
    }
    if (freeCount > 1) {
        *error = tr(N("There's more than one way to balance this: it's several reactions at once"));
        return {};
    }
    int freeColumn = 0;
    while (std::find(pivotColumns.begin(), pivotColumns.end(), freeColumn) != pivotColumns.end())
        ++freeColumn;
    std::vector<Fraction> solution(columns);
    solution[freeColumn] = Fraction(1);
    for (int r = 0; r < int(pivotColumns.size()); ++r)
        solution[pivotColumns[r]] = Fraction(0) - matrix[r][freeColumn];

    long long common = 1;
    for (const Fraction &value : solution)
        common = std::lcm(common, value.d);
    std::vector<long long> coefficients;
    long long divisor = 0;
    for (const Fraction &value : solution) {
        coefficients.push_back(value.n * (common / value.d));
        divisor = std::gcd(divisor, std::llabs(coefficients.back()));
    }
    if (divisor > 1) {
        for (long long &value : coefficients)
            value /= divisor;
    }
    if (std::all_of(coefficients.begin(), coefficients.end(), [](long long v) { return v <= 0; })) {
        for (long long &value : coefficients)
            value = -value;
    }
    for (int c = 0; c < columns; ++c) {
        if (coefficients[c] <= 0) {
            *error = coefficients[c] == 0
                ? tr(N("A substance takes no part: check the formulas"))
                : tr(N("A substance seems to be on the wrong side"));
            return {};
        }
    }
    return coefficients;
}

QVariantMap Chemistry::analyze(const QString &text) const {
    QVariantMap result{{"ok", false}};
    const QString trimmed = text.trimmed();
    if (trimmed.isEmpty()) {
        result.insert(QStringLiteral("error"), tr(N("Enter a formula or a reaction")));
        return result;
    }

    std::vector<Species> species;
    QString error;
    if (!readReaction(trimmed, &species, &error)) {
        Counts counts;
        if (!parseFormula(trimmed, &counts, &error)) {
            result.insert(QStringLiteral("error"), error);
            return result;
        }
        const double mass = molarMass(counts);
        result.insert(QStringLiteral("kind"), QStringLiteral("compound"));
        result.insert(QStringLiteral("species"), QVariantList{QVariantMap{
            {"formula", prettyFormula(trimmed)}, {"plain", normalizeFormula(trimmed)}, {"coefficient", 1},
            {"side", 0}, {"molarMass", mass}, {"molarMassText", Sciences::formatScience(mass)}}});
        result.insert(QStringLiteral("ok"), true);
        return result;
    }
    result.insert(QStringLiteral("kind"), QStringLiteral("reaction"));
    if (!error.isEmpty()) {
        result.insert(QStringLiteral("error"), error);
        return result;
    }

    std::vector<Counts> reactants, products;
    for (const Species &item : species)
        (item.side == 0 ? reactants : products).push_back(item.counts);
    const std::vector<long long> coefficients = balance(reactants, products, &error);

    QVariantList list;
    QStringList sides[2];
    for (int i = 0; i < int(species.size()); ++i) {
        const Species &item = species[i];
        const long long coefficient = coefficients.empty() ? 1 : coefficients[i];
        const QString pretty = prettyFormula(item.typed);
        const double mass = molarMass(item.counts);
        list << QVariantMap{{"formula", pretty}, {"plain", item.typed}, {"coefficient", coefficient},
                            {"side", item.side}, {"molarMass", mass},
                            {"molarMassText", Sciences::formatScience(mass)}};
        sides[item.side] << (coefficient == 1 ? pretty : QString::number(coefficient) + pretty);
    }
    result.insert(QStringLiteral("species"), list);
    if (coefficients.empty()) {
        result.insert(QStringLiteral("error"), error);
        return result;
    }
    result.insert(QStringLiteral("equation"),
                  sides[0].join(QStringLiteral(" + ")) + QStringLiteral(" → ") + sides[1].join(QStringLiteral(" + ")));
    result.insert(QStringLiteral("ok"), true);
    return result;
}

QVariantMap Chemistry::compound(const QString &formula) const {
    QVariantMap result{{"ok", false}};
    Counts counts;
    QString error;
    if (!parseFormula(formula, &counts, &error)) {
        result.insert(QStringLiteral("error"), error);
        return result;
    }
    const double mass = molarMass(counts);
    result.insert(QStringLiteral("formula"), prettyFormula(formula));
    result.insert(QStringLiteral("molarMass"), mass);
    result.insert(QStringLiteral("molarMassText"), Sciences::formatScience(mass));

    QVariantList composition;
    for (auto it = counts.begin(); it != counts.end(); ++it) {
        if (it.key() == QLatin1String("+"))
            continue;
        const double share = mass > 0 ? atomicMass(it.key()) * it.value() / mass * 100 : 0;
        composition << QVariantMap{{"symbol", it.key()}, {"count", it.value()},
                                   {"percentText", Sciences::formatScience(std::round(share * 100) / 100)},
                                   {"color", elementColor(it.key())}};
    }
    result.insert(QStringLiteral("composition"), composition);

    Counts neutral = counts;
    neutral.remove(QStringLiteral("+"));
    int atoms = 0;
    for (int count : neutral)
        atoms += count;
    Molecule molecule;
    const auto known = knownByFormula().constFind(hillFormula(neutral));
    if (known != knownByFormula().constEnd()) {
        parseSmiles(QString::fromLatin1(knownMolecules()[*known].smiles), &molecule);
        result.insert(QStringLiteral("name"), tr(knownMolecules()[*known].name));
        result.insert(QStringLiteral("structure"), QStringLiteral("known"));
    } else if (atoms > 0 && atoms <= 60) {
        molecule = guessMolecule(neutral);
        result.insert(QStringLiteral("structure"), QStringLiteral("approximate"));
    } else {
        result.insert(QStringLiteral("structure"), QStringLiteral("none"));
    }
    if (!molecule.atoms.empty()) {
        layOut(molecule);
        result.insert(QStringLiteral("scene"), moleculeScene(molecule));
    } else {
        result.insert(QStringLiteral("scene"), QVariantList());
    }
    result.insert(QStringLiteral("ok"), true);
    return result;
}

QVariantMap Chemistry::amounts(const QString &reaction, int index, const QString &grams) const {
    QVariantMap result{{"ok", false}};
    const QVariantMap analysis = analyze(reaction);
    const QVariantList species = analysis.value(QStringLiteral("species")).toList();
    if (!analysis.value(QStringLiteral("ok")).toBool() || index < 0 || index >= species.size()) {
        result.insert(QStringLiteral("error"), analysis.value(QStringLiteral("error")));
        return result;
    }
    QString body = grams.trimmed();
    body.replace(QLatin1Char(','), QLatin1Char('.'));
    bool ok = false;
    const double mass = body.toDouble(&ok);
    if (!ok || !(mass > 0)) {
        result.insert(QStringLiteral("error"), tr(N("Enter a mass in grams")));
        return result;
    }
    const QVariantMap given = species[index].toMap();
    const double moles = mass / given.value(QStringLiteral("molarMass")).toDouble()
        / given.value(QStringLiteral("coefficient")).toDouble();
    QVariantList rows;
    for (const QVariant &item : species) {
        const QVariantMap map = item.toMap();
        const double n = moles * map.value(QStringLiteral("coefficient")).toDouble();
        rows << QVariantMap{{"formula", map.value(QStringLiteral("formula"))},
                            {"side", map.value(QStringLiteral("side"))},
                            {"molesText", Sciences::formatScience(n)},
                            {"massText", Sciences::formatScience(n * map.value(QStringLiteral("molarMass")).toDouble())}};
    }
    result.insert(QStringLiteral("rows"), rows);
    result.insert(QStringLiteral("ok"), true);
    return result;
}

void Chemistry::copyText(const QString &text) const {
    if (QClipboard *clipboard = QGuiApplication::clipboard())
        clipboard->setText(text);
}

QVariantList Chemistry::elements() const {
    QVariantList list;
    for (int z = 1; z <= 118; ++z) {
        int period, group, row, column;
        place(z, &period, &group, &row, &column);
        const Category category = categoryOf(z);
        list << QVariantMap{{"z", z}, {"symbol", QString::fromLatin1(elementTable[z - 1].symbol)},
                            {"name", tr(elementNames[z - 1])}, {"mass", elementTable[z - 1].mass},
                            {"row", row}, {"column", column}, {"color", categoryColor(category)},
                            {"category", tr(categoryName(category))}};
    }
    return list;
}

QVariantMap Chemistry::element(int z, double phase) const {
    if (z < 1 || z > 118)
        return {{"ok", false}};
    int period, group, row, column;
    place(z, &period, &group, &row, &column);
    const Category category = categoryOf(z);
    const int ve = valenceElectrons(z);
    // The block of the subshell being filled; helium sits over the p-block
    // but fills 1s.
    char block = 's';
    if (category == Category::Lanthanide || category == Category::Actinide)
        block = 'f';
    else if (group >= 3 && group <= 12)
        block = 'd';
    else if (group >= 13 && z != 2)
        block = 'p';
    QStringList shellText;
    for (const QVariant &count : shellCounts(z))
        shellText << count.toString();
    return {
        {"ok", true}, {"z", z}, {"symbol", QString::fromLatin1(elementTable[z - 1].symbol)},
        {"name", tr(elementNames[z - 1])}, {"mass", elementTable[z - 1].mass},
        {"massText", Sciences::formatScience(elementTable[z - 1].mass)}, {"period", period},
        {"group", group}, {"block", QString(QLatin1Char(block))}, {"category", tr(categoryName(category))},
        {"color", categoryColor(category)}, {"configuration", configurationText(z)},
        {"shells", shellText.join(QStringLiteral(", "))},
        {"valence", ve >= 0 ? QVariant(ve == 8 && z != 2 ? 8 : ve) : QVariant()},
        {"radius", covalentRadius(QString::fromLatin1(elementTable[z - 1].symbol))},
        {"scene", atomScene(z, phase)},
    };
}

QVariantList Chemistry::atom(int z, double phase) const {
    return z >= 1 && z <= 118 ? atomScene(z, phase) : QVariantList();
}

QVariantMap Chemistry::reacting(const QString &reaction, const QVariantMap &grams) const {
    QVariantMap result{{"ok", false}};
    const QVariantMap analysis = analyze(reaction);
    const QVariantList species = analysis.value(QStringLiteral("species")).toList();
    if (!analysis.value(QStringLiteral("ok")).toBool()) {
        result.insert(QStringLiteral("error"), analysis.value(QStringLiteral("error")));
        return result;
    }
    // How many times the reaction can run on each reactant given; the
    // smallest decides, and that reactant is the limiting one.
    double runs = std::numeric_limits<double>::infinity();
    int limiting = -1;
    QVariantMap errors;
    std::vector<double> given(species.size(), -1);
    for (int i = 0; i < species.size(); ++i) {
        const QString text = grams.value(QString::number(i)).toString().trimmed();
        if (text.isEmpty())
            continue;
        QString body = text;
        body.replace(QLatin1Char(','), QLatin1Char('.'));
        bool ok = false;
        const double mass = body.toDouble(&ok);
        if (!ok || !(mass > 0)) {
            errors.insert(QString::number(i), tr(N("Enter a mass in grams")));
            continue;
        }
        given[i] = mass;
        const QVariantMap map = species[i].toMap();
        if (map.value(QStringLiteral("side")).toInt() != 0)
            continue;
        const double n = mass / map.value(QStringLiteral("molarMass")).toDouble()
            / map.value(QStringLiteral("coefficient")).toDouble();
        if (n < runs) {
            runs = n;
            limiting = i;
        }
    }
    result.insert(QStringLiteral("errors"), errors);
    if (limiting < 0) {
        result.insert(QStringLiteral("error"), tr(N("Enter the mass of at least one reactant")));
        return result;
    }
    QVariantList rows;
    for (int i = 0; i < species.size(); ++i) {
        const QVariantMap map = species[i].toMap();
        const double molar = map.value(QStringLiteral("molarMass")).toDouble();
        const double n = runs * map.value(QStringLiteral("coefficient")).toDouble();
        const bool reactant = map.value(QStringLiteral("side")).toInt() == 0;
        QVariantMap row{{"formula", map.value(QStringLiteral("formula"))}, {"side", map.value(QStringLiteral("side"))},
                        {"molesText", Sciences::formatScience(n)}, {"massText", Sciences::formatScience(n * molar)},
                        {"limiting", i == limiting}};
        // What a reactant has left over when another runs out first.
        if (reactant && given[i] > 0 && i != limiting)
            row.insert(QStringLiteral("leftText"), Sciences::formatScience(std::max(0.0, given[i] - n * molar)));
        rows << row;
    }
    result.insert(QStringLiteral("rows"), rows);
    result.insert(QStringLiteral("limiting"), limiting);
    result.insert(QStringLiteral("ok"), true);
    return result;
}

double Chemistry::molarMassOf(const QString &formula, bool *ok) {
    Counts counts;
    QString error;
    *ok = parseFormula(formula, &counts, &error) && !counts.isEmpty();
    return *ok ? molarMass(counts) : 0;
}
