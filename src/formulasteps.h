#pragma once

#include "expression.h"

#include <QString>
#include <functional>
#include <vector>

// Working shown for a formula, as a textbook would: the formula rearranged
// for the unknown, the numbers put in, and the answer. Terms come from
// Expression::term() of text compiled without degrees, so sin(θ) reads as
// written; angles are still evaluated in degrees, as the formulas mean them.
namespace FormulaSteps {
using Term = Expression::Term;

// How a variable is shown: its symbol in the formula, its value when the
// numbers go in.
using Namer = std::function<QString(int variable)>;

bool contains(const Term &term, int variable);
int count(const Term &term, int variable);

// Rearranges left = right for the variable, which must appear once, by
// undoing each operation around it. False when it appears more than once
// or under a function with no inverse here.
bool isolate(const Term &left, const Term &right, int variable, Term *solved);

// The term as a person writes it: 0.5·ρ·v², (F₁ − F₂) / m, √(L / g).
QString print(const Term &term, const Namer &name);

// The term as text the expression parser reads back, in radians as the
// graph wants it: trigonometry, which the formulas take in degrees, is
// converted on the way in and out.
QString printPlain(const Term &term, const Namer &name);

// Its value with the variables given, trigonometry in degrees. NaN for
// what it can't work out.
double evaluate(const Term &term, const std::vector<double> &values);
}
