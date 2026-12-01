#pragma once

#include <QMap>
#include <QObject>
#include <QString>
#include <QVariantList>
#include <QVariantMap>
#include <vector>

// The Chemistry mode: molar masses from formulas, balanced reactions, the
// masses that react, and a 3D ball-and-stick model of a molecule.
//
// A formula is written the usual way: H2O, Ca(OH)2, CuSO4·5H2O, and a
// charge goes after ^ (SO4^2-, Fe^3+) or as trailing signs (Na+, Cl-). A
// reaction is two sides of formulas joined by =, -> or →; any coefficients
// typed are ignored and worked out again.
class Chemistry : public QObject {
    Q_OBJECT

public:
    explicit Chemistry(QObject *parent = nullptr);

    // A formula or a reaction. For a formula: {ok, error, kind: "compound",
    // species: [species]}. For a reaction: {ok, error, kind: "reaction",
    // equation, species: [species]}, where each species is {formula, plain,
    // coefficient, side (0 reactant, 1 product), molarMass, molarMassText}.
    Q_INVOKABLE QVariantMap analyze(const QString &text) const;
    // One compound in detail: {ok, error, formula, name, molarMass,
    // molarMassText, composition: [{symbol, count, percentText, color}],
    // structure: "known" | "approximate" | "none", scene}.
    Q_INVOKABLE QVariantMap compound(const QString &formula) const;
    // The amounts that react when the given mass in grams of species index
    // takes part: {ok, error, rows: [{formula, molesText, massText}]}.
    Q_INVOKABLE QVariantMap amounts(const QString &reaction, int index, const QString &grams) const;
    Q_INVOKABLE void copyText(const QString &text) const;

    // Element symbol to count, with the charge under the key "+".
    using Counts = QMap<QString, int>;
    static bool parseFormula(const QString &text, Counts *counts, QString *error);
    static double molarMass(const Counts &counts);
    // Hill order: C, then H, then the rest alphabetically: "C2H6O".
    static QString hillFormula(const Counts &counts);
    // H2SO4 → H₂SO₄, SO4^2- → SO₄²⁻.
    static QString prettyFormula(const QString &text);
    // The smallest whole coefficients, reactants then products, or an
    // empty list with the reason.
    static std::vector<long long> balance(const std::vector<Counts> &reactants,
                                          const std::vector<Counts> &products, QString *error);
};
