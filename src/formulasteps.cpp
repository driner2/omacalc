#include "formulasteps.h"

#include "sciences.h"

#include <QHash>
#include <cmath>
#include <limits>

namespace FormulaSteps {
namespace {
constexpr double pi = 3.14159265358979323846;
constexpr double degree = pi / 180;

Term number(double value) {
    Term term;
    term.value = value;
    return term;
}

Term combine(Term::Kind kind, Term a, Term b) {
    Term term;
    term.kind = kind;
    term.arguments = {std::move(a), std::move(b)};
    return term;
}

Term call(const QString &name, Term argument) {
    Term term;
    term.kind = Term::Call;
    term.function = name;
    term.arguments = {std::move(argument)};
    return term;
}

bool isNumber(const Term &term, double value) {
    return term.kind == Term::Number && term.value == value;
}

// A whole-number exponent, possibly negative, written as a number or as
// −number, which can be shown as superscript.
bool smallInteger(const Term &term, int *value) {
    double v;
    if (term.kind == Term::Number)
        v = term.value;
    else if (term.kind == Term::Negate && term.arguments.size() == 1 && term.arguments[0].kind == Term::Number)
        v = -term.arguments[0].value;
    else
        return false;
    if (v != std::round(v) || std::fabs(v) > 99)
        return false;
    *value = int(v);
    return true;
}

QString superscript(int value) {
    static const QString digits = QStringLiteral("⁰¹²³⁴⁵⁶⁷⁸⁹");
    QString text = value < 0 ? QStringLiteral("⁻") : QString();
    for (const QChar c : QString::number(std::abs(value)))
        text += digits.at(c.digitValue());
    return text;
}

int precedence(const Term &term) {
    switch (term.kind) {
    case Term::Add:
    case Term::Subtract: return 1;
    case Term::Multiply:
    case Term::Divide: return 2;
    case Term::Negate: return 3;
    case Term::Power: return 4;
    default: return 5;
    }
}

QString printNumber(double value) {
    if (std::fabs(value - pi) < 1e-12)
        return QStringLiteral("π");
    if (std::fabs(value - 2 * pi) < 1e-12)
        return QStringLiteral("2π");
    return Sciences::formatScience(value);
}

QString printIn(const Term &term, const Namer &name, int outer) {
    QString text;
    const int mine = precedence(term);
    const auto arg = [&](int i, int needed) { return printIn(term.arguments[i], name, needed); };
    switch (term.kind) {
    case Term::Number: {
        text = printNumber(term.value);
        // 6.67 × 10⁻¹¹ inside a product reads better bracketed.
        if (outer >= 2 && (text.contains(QChar(0x00D7)) || text.startsWith(QChar(0x2212))))
            text = QLatin1Char('(') + text + QLatin1Char(')');
        return text;
    }
    case Term::Variable: {
        text = name(term.variable);
        if (outer >= 2 && (text.startsWith(QChar(0x2212)) || text.contains(QChar(0x00D7))))
            text = QLatin1Char('(') + text + QLatin1Char(')');
        if (outer >= 1 && text.startsWith(QChar(0x2212)) && !text.startsWith(QLatin1Char('(')))
            text = QLatin1Char('(') + text + QLatin1Char(')');
        return text;
    }
    case Term::Negate: text = QStringLiteral("−") + arg(0, 3); break;
    case Term::Add: text = arg(0, 1) + QStringLiteral(" + ") + arg(1, 1); break;
    case Term::Subtract: text = arg(0, 1) + QStringLiteral(" − ") + arg(1, 2); break;
    case Term::Multiply: text = arg(0, 2) + QStringLiteral("·") + arg(1, 2); break;
    case Term::Divide: text = arg(0, 2) + QStringLiteral(" / ") + arg(1, 3); break;
    case Term::Power: {
        int exponent = 0;
        if (isNumber(term.arguments[1], 0.5))
            return QStringLiteral("√(") + arg(0, 0) + QLatin1Char(')');
        if (smallInteger(term.arguments[1], &exponent))
            text = arg(0, 5) + superscript(exponent);
        else
            text = arg(0, 5) + QStringLiteral("^(") + arg(1, 0) + QLatin1Char(')');
        break;
    }
    case Term::Factorial: text = arg(0, 5) + QLatin1Char('!'); break;
    case Term::Call: {
        if (term.function == QLatin1String("sqrt") && term.arguments.size() == 1)
            return QStringLiteral("√(") + arg(0, 0) + QLatin1Char(')');
        if (term.function == QLatin1String("abs") && term.arguments.size() == 1)
            return QLatin1Char('|') + arg(0, 0) + QLatin1Char('|');
        QStringList parts;
        for (int i = 0; i < int(term.arguments.size()); ++i)
            parts << arg(i, 0);
        return term.function + QLatin1Char('(') + parts.join(QStringLiteral(", ")) + QLatin1Char(')');
    }
    }
    return mine < outer ? QLatin1Char('(') + text + QLatin1Char(')') : text;
}

double applyFunction(const QString &name, const std::vector<double> &a) {
    static const QHash<QString, int> ids = {
        {"sin", 1}, {"cos", 2}, {"tan", 3}, {"asin", 4}, {"acos", 5}, {"atan", 6}, {"sqrt", 7},
        {"ln", 8}, {"exp", 9}, {"lg", 10}, {"log", 10}, {"abs", 11}, {"cbrt", 12}, {"min", 13},
        {"max", 14}, {"log2", 15},
    };
    const double x = a.empty() ? std::numeric_limits<double>::quiet_NaN() : a[0];
    switch (ids.value(name)) {
    case 1: return std::sin(x * degree);
    case 2: return std::cos(x * degree);
    case 3: return std::tan(x * degree);
    case 4: return std::asin(x) / degree;
    case 5: return std::acos(x) / degree;
    case 6: return std::atan(x) / degree;
    case 7: return std::sqrt(x);
    case 8: return std::log(x);
    case 9: return std::exp(x);
    case 10: return a.size() == 2 ? std::log(x) / std::log(a[1]) : std::log10(x);
    case 11: return std::fabs(x);
    case 12: return std::cbrt(x);
    case 13: return a.size() == 2 ? std::min(x, a[1]) : x;
    case 14: return a.size() == 2 ? std::max(x, a[1]) : x;
    case 15: return std::log2(x);
    }
    return std::numeric_limits<double>::quiet_NaN();
}
}

QString printPlain(const Term &term, const Namer &name) {
    const auto arg = [&](int i) { return printPlain(term.arguments[i], name); };
    switch (term.kind) {
    case Term::Number: {
        // Every digit, so the curve passes exactly through the answer.
        QString text = QString::number(term.value, 'g', 17).replace(QStringLiteral("e+"), QStringLiteral("e"));
        if (text.contains(QLatin1Char('e')))
            text = text.replace(QStringLiteral("e"), QStringLiteral("*10^(")) + QLatin1Char(')');
        return text.contains(QLatin1Char('*')) || term.value < 0 ? QLatin1Char('(') + text + QLatin1Char(')') : text;
    }
    case Term::Variable: return QLatin1Char('(') + name(term.variable) + QLatin1Char(')');
    case Term::Negate: return QStringLiteral("(-") + arg(0) + QLatin1Char(')');
    case Term::Add: return QLatin1Char('(') + arg(0) + QLatin1Char('+') + arg(1) + QLatin1Char(')');
    case Term::Subtract: return QLatin1Char('(') + arg(0) + QLatin1Char('-') + arg(1) + QLatin1Char(')');
    case Term::Multiply: return QLatin1Char('(') + arg(0) + QLatin1Char('*') + arg(1) + QLatin1Char(')');
    case Term::Divide: return QLatin1Char('(') + arg(0) + QLatin1Char('/') + arg(1) + QLatin1Char(')');
    case Term::Power: return QLatin1Char('(') + arg(0) + QStringLiteral(")^(") + arg(1) + QLatin1Char(')');
    case Term::Factorial: return QLatin1Char('(') + arg(0) + QStringLiteral(")!");
    case Term::Call: {
        static const QStringList angleIn = {"sin", "cos", "tan"};
        static const QStringList angleOut = {"asin", "acos", "atan"};
        QStringList parts;
        for (int i = 0; i < int(term.arguments.size()); ++i)
            parts << arg(i);
        if (angleIn.contains(term.function))
            return term.function + QStringLiteral("((") + parts.join(QLatin1Char(',')) + QStringLiteral(")*pi/180)");
        if (angleOut.contains(term.function))
            return QStringLiteral("(") + term.function + QLatin1Char('(') + parts.join(QLatin1Char(','))
                + QStringLiteral(")*180/pi)");
        return term.function + QLatin1Char('(') + parts.join(QLatin1Char(',')) + QLatin1Char(')');
    }
    }
    return QStringLiteral("0");
}

bool contains(const Term &term, int variable) {
    return count(term, variable) > 0;
}

int count(const Term &term, int variable) {
    if (term.kind == Term::Variable)
        return term.variable == variable ? 1 : 0;
    int total = 0;
    for (const Term &argument : term.arguments)
        total += count(argument, variable);
    return total;
}

bool isolate(const Term &leftIn, const Term &rightIn, int variable, Term *solved) {
    const int onLeft = count(leftIn, variable), onRight = count(rightIn, variable);
    if (onLeft + onRight != 1)
        return false;
    Term left = onLeft ? leftIn : rightIn;
    Term right = onLeft ? rightIn : leftIn;
    // Peel one operation at a time off the side holding the variable and
    // do its opposite to the other side.
    for (int guard = 0; guard < 64; ++guard) {
        if (left.kind == Term::Variable) {
            *solved = right;
            return true;
        }
        if (left.arguments.empty())
            return false;
        const bool inFirst = contains(left.arguments[0], variable);
        const Term a = left.arguments[0];
        const Term b = left.arguments.size() > 1 ? left.arguments[1] : Term();
        switch (left.kind) {
        case Term::Add:
            right = combine(Term::Subtract, right, inFirst ? b : a);
            left = inFirst ? a : b;
            break;
        case Term::Subtract:
            right = inFirst ? combine(Term::Add, right, b) : combine(Term::Subtract, a, right);
            left = inFirst ? a : b;
            break;
        case Term::Multiply:
            right = combine(Term::Divide, right, inFirst ? b : a);
            left = inFirst ? a : b;
            break;
        case Term::Divide:
            right = inFirst ? combine(Term::Multiply, right, b) : combine(Term::Divide, a, right);
            left = inFirst ? a : b;
            break;
        case Term::Negate: {
            Term negated;
            negated.kind = Term::Negate;
            negated.arguments = {right};
            right = negated;
            left = a;
            break;
        }
        case Term::Power:
            if (inFirst) {
                if (isNumber(b, 2))
                    right = call(QStringLiteral("sqrt"), right);
                else if (isNumber(b, 0.5))
                    right = combine(Term::Power, right, number(2));
                else
                    right = combine(Term::Power, right, combine(Term::Divide, number(1), b));
                left = a;
            } else {
                right = combine(Term::Divide, call(QStringLiteral("ln"), right), call(QStringLiteral("ln"), a));
                left = b;
            }
            break;
        case Term::Call: {
            if (left.arguments.size() != 1)
                return false;
            static const QHash<QString, QString> inverse = {
                {"sin", "asin"}, {"cos", "acos"}, {"tan", "atan"}, {"asin", "sin"}, {"acos", "cos"},
                {"atan", "tan"}, {"ln", "exp"}, {"exp", "ln"},
            };
            if (left.function == QLatin1String("sqrt"))
                right = combine(Term::Power, right, number(2));
            else if (left.function == QLatin1String("lg") || left.function == QLatin1String("log"))
                right = combine(Term::Power, number(10), right);
            else if (inverse.contains(left.function))
                right = call(inverse.value(left.function), right);
            else
                return false;
            left = a;
            break;
        }
        default:
            return false;
        }
    }
    return false;
}

QString print(const Term &term, const Namer &name) {
    return printIn(term, name, 0);
}

double evaluate(const Term &term, const std::vector<double> &values) {
    const auto at = [&](int i) { return evaluate(term.arguments[i], values); };
    switch (term.kind) {
    case Term::Number: return term.value;
    case Term::Variable:
        return term.variable >= 0 && term.variable < int(values.size()) ? values[term.variable]
                                                                         : std::numeric_limits<double>::quiet_NaN();
    case Term::Negate: return -at(0);
    case Term::Add: return at(0) + at(1);
    case Term::Subtract: return at(0) - at(1);
    case Term::Multiply: return at(0) * at(1);
    case Term::Divide: return at(0) / at(1);
    case Term::Power: return std::pow(at(0), at(1));
    case Term::Factorial: return std::tgamma(at(0) + 1);
    case Term::Call: {
        std::vector<double> arguments;
        for (int i = 0; i < int(term.arguments.size()); ++i)
            arguments.push_back(at(i));
        return applyFunction(term.function, arguments);
    }
    }
    return std::numeric_limits<double>::quiet_NaN();
}
}
