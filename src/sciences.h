#pragma once

#include <QObject>
#include <QString>
#include <QStringList>
#include <QVariantList>
#include <QVariantMap>
#include <functional>

// The Geometry and Physics modes: a catalog of calculators, each a formula
// over named quantities. A calculator with an equation, such as F = m·a, can
// be solved for any one of its quantities from the others; a shape, such as
// a cylinder, takes its dimensions and works out the rest. Each calculator
// also draws a 3D scene of what it describes, for SceneView.
class Sciences : public QObject {
    Q_OBJECT

public:
    explicit Sciences(QObject *parent = nullptr);

    // [{id, group, name, formula, solvable, animated, search}] for "geometry" or
    // "physics", in display order.
    Q_INVOKABLE QVariantList calculators(const QString &field) const;
    // The calculator with its quantities: {id, name, formula, solvable,
    // animated, unknown, variables: [{id, symbol, name, unit, text}],
    // outputs: [{symbol, name, unit}]}. Empty for an unknown id.
    Q_INVOKABLE QVariantMap calculator(const QString &id) const;
    // Works out the calculator from the typed values (id → text, each an
    // expression). For an equation, unknown names the quantity to solve
    // for. Returns {ok, error, errors: {id: message}, value, text, plain,
    // numbers: {id: value}, outputs: [{symbol, name, unit, text, plain}]}.
    // units maps a quantity's id to the unit it is typed in (from
    // unitChoices); the answer comes back in its quantity's chosen unit as
    // "unit". "steps" is the working: [{label, text}], and each output
    // carries its own as "working".
    Q_INVOKABLE QVariantMap solve(const QString &id, const QVariantMap &texts,
                                  const QString &unknown = QString(), const QVariantMap &units = {}) const;
    // The units a quantity in this SI unit can be typed in, the SI one
    // first; empty when there is no choice.
    Q_INVOKABLE QVariantList unitChoices(const QString &unit) const;
    static double unitFactor(const QString &unit, const QString &choice);
    // An SI value as typed in another unit: 25 (m/s) in km/h is "90".
    Q_INVOKABLE QString inUnit(double value, const QString &unit, const QString &choice) const;
    // The 3D scene for the given quantities (id → number). phase runs from
    // 0 to 1 and back to 0 for the animated scenes.
    Q_INVOKABLE QVariantList scene(const QString &id, const QVariantMap &numbers,
                                   double phase = 0, const QString &accent = QString()) const;
    // How the answer changes with one other quantity, the rest held at
    // their values (id → number, in SI): {ok, error, function (of x, for
    // GraphView), from, to, x, y (the point now), xName, yName}. For a
    // shape, its first measure is plotted.
    Q_INVOKABLE QVariantMap graph(const QString &id, const QVariantMap &numbers, const QString &unknown,
                                  const QString &along) const;
    // Physical constants to put into a field: [{symbol, name, value (to
    // type), text (to read), unit}].
    Q_INVOKABLE QVariantList constants() const;
    Q_INVOKABLE void copyText(const QString &text) const;

    // A number for reading: 1 234.5678, or 6.674 × 10⁻¹¹ when it is very
    // large or small.
    static QString formatScience(double value);
    // A number to type back in: 6.674*10^(-11).
    static QString plainScience(double value);
    // A root of f in the range, preferring the one a person means: the
    // smallest positive one for a length or time, the smallest in size for
    // a signed quantity. NaN when there is none.
    enum class Range { Positive, Signed, Angle };
    // The four colour bands that mark a resistor of this value, by name:
    // 4.7 kΩ is {"yellow", "violet", "red", "gold"}, read as 47 × 10² with
    // ±5 % tolerance. The value is rounded to two significant digits.
    static QStringList resistorBands(double ohms);
    static double findRoot(const std::function<double(double)> &f, Range range);
};
