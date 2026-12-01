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
    Q_INVOKABLE QVariantMap solve(const QString &id, const QVariantMap &texts,
                                  const QString &unknown = QString()) const;
    // The 3D scene for the given quantities (id → number). phase runs from
    // 0 to 1 and back to 0 for the animated scenes.
    Q_INVOKABLE QVariantList scene(const QString &id, const QVariantMap &numbers,
                                   double phase = 0, const QString &accent = QString()) const;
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
