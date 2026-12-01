#include "sciences.h"

#include "backend.h"
#include "chemistry.h"
#include "expression.h"
#include "formulasteps.h"

#include <QClipboard>
#include <QColor>
#include <QCoreApplication>
#include <QGuiApplication>
#include <QHash>
#include <QLocale>
#include <array>
#include <algorithm>
#include <cmath>
#include <limits>
#include <vector>

#define N(text) QT_TRANSLATE_NOOP("Sciences", text)

namespace {
constexpr double pi = 3.14159265358979323846;
constexpr double notANumber = std::numeric_limits<double>::quiet_NaN();
using Range = Sciences::Range;
constexpr Range P = Range::Positive;
constexpr Range S = Range::Signed;
constexpr Range A = Range::Angle;


struct Var {
    const char *id;
    const char *symbol;
    const char *name;
    const char *unit;
    const char *text;   // The starting value, typed as a person would.
    Range range;
};

struct Output {
    const char *symbol;
    const char *name;
    const char *unit;
    const char *expression;
};

// Ids are letters only: a digit inside a name reads as multiplication.
// Equations and outputs are compiled in degrees, so an angle typed as 30
// means 30°.
struct Calculator {
    const char *id;
    const char *field;
    const char *group;
    const char *name;
    const char *formula;
    const char *equation;  // Empty for a shape, which only has outputs.
    const char *unknown;   // What is solved for at first.
    std::vector<Var> variables;
    std::vector<Output> outputs;
    bool animated = false;
};

const char *const length = "";
const char *const g0 = "9.80665";

const std::vector<Calculator> &catalog() {
    static const std::vector<Calculator> calculators = {
        // ---- Geometry: plane figures ----
        {"square", "geometry", N("Plane figures"), N("Square"), "A = a²", "", "", {
            {"a", "a", N("Side"), length, "3", P}},
         {{"A", N("Area"), "", "a^2"}, {"P", N("Perimeter"), "", "4*a"},
          {"d", N("Diagonal"), "", "a*sqrt(2)"}}},
        {"rectangle", "geometry", N("Plane figures"), N("Rectangle"), "A = a·b", "", "", {
            {"a", "a", N("Length"), length, "5", P}, {"b", "b", N("Width"), length, "3", P}},
         {{"A", N("Area"), "", "a*b"}, {"P", N("Perimeter"), "", "2*(a+b)"},
          {"d", N("Diagonal"), "", "sqrt(a^2+b^2)"}}},
        {"triangle", "geometry", N("Plane figures"), N("Triangle (three sides)"),
         "A = √(s(s−a)(s−b)(s−c))", "", "", {
            {"a", "a", N("Side a"), length, "5", P}, {"b", "b", N("Side b"), length, "6", P},
            {"c", "c", N("Side c"), length, "7", P}},
         {{"A", N("Area"), "", "sqrt((a+b+c)*(-a+b+c)*(a-b+c)*(a+b-c))/4"},
          {"P", N("Perimeter"), "", "a+b+c"},
          {"α", N("Angle opposite a"), "°", "acos((b^2+c^2-a^2)/(2*b*c))"},
          {"β", N("Angle opposite b"), "°", "acos((a^2+c^2-b^2)/(2*a*c))"},
          {"γ", N("Angle opposite c"), "°", "acos((a^2+b^2-c^2)/(2*a*b))"},
          {"h", N("Height onto c"), "", "sqrt((a+b+c)*(-a+b+c)*(a-b+c)*(a+b-c))/(2*c)"}}},
        {"circle", "geometry", N("Plane figures"), N("Circle"), "A = πr²", "", "", {
            {"r", "r", N("Radius"), length, "2", P}},
         {{"d", N("Diameter"), "", "2*r"}, {"C", N("Circumference"), "", "2*pi*r"},
          {"A", N("Area"), "", "pi*r^2"}}},
        {"ellipse", "geometry", N("Plane figures"), N("Ellipse"), "A = πab", "", "", {
            {"a", "a", N("Semi-major axis"), length, "4", P}, {"b", "b", N("Semi-minor axis"), length, "2.5", P}},
         {{"A", N("Area"), "", "pi*a*b"},
          {"P", N("Perimeter (Ramanujan)"), "", "pi*(3*(a+b) - sqrt((3*a+b)*(a+3*b)))"},
          {"ε", N("Eccentricity"), "", "sqrt(1 - (min(a,b)/max(a,b))^2)"}}},
        {"trapezoid", "geometry", N("Plane figures"), N("Trapezoid (isosceles)"), "A = (a+b)/2 · h", "", "", {
            {"a", "a", N("Bottom base"), length, "6", P}, {"b", "b", N("Top base"), length, "3", P},
            {"h", "h", N("Height"), length, "2.5", P}},
         {{"A", N("Area"), "", "(a+b)/2*h"}, {"l", N("Leg"), "", "sqrt(h^2 + ((a-b)/2)^2)"},
          {"P", N("Perimeter"), "", "a + b + 2*sqrt(h^2 + ((a-b)/2)^2)"}}},
        {"parallelogram", "geometry", N("Plane figures"), N("Parallelogram"), "A = a·b·sin θ", "", "", {
            {"a", "a", N("Base"), length, "5", P}, {"b", "b", N("Side"), length, "3", P},
            {"th", "θ", N("Angle"), "°", "60", A}},
         {{"A", N("Area"), "", "a*b*sin(th)"}, {"P", N("Perimeter"), "", "2*(a+b)"},
          {"p", N("Long diagonal"), "", "sqrt(a^2+b^2+2*a*b*cos(th))"},
          {"q", N("Short diagonal"), "", "sqrt(a^2+b^2-2*a*b*cos(th))"}}},
        {"rhombus", "geometry", N("Plane figures"), N("Rhombus"), "A = p·q / 2", "", "", {
            {"p", "p", N("Diagonal p"), length, "6", P}, {"q", "q", N("Diagonal q"), length, "4", P}},
         {{"A", N("Area"), "", "p*q/2"}, {"a", N("Side"), "", "sqrt(p^2+q^2)/2"},
          {"P", N("Perimeter"), "", "2*sqrt(p^2+q^2)"}}},
        {"polygon", "geometry", N("Plane figures"), N("Regular polygon"), "A = n·a² / (4·tan(180°/n))", "", "", {
            {"n", "n", N("Number of sides"), "", "6", P}, {"a", "a", N("Side"), length, "2", P}},
         {{"A", N("Area"), "", "n*a^2/(4*tan(180/n))"}, {"P", N("Perimeter"), "", "n*a"},
          {"R", N("Circumradius"), "", "a/(2*sin(180/n))"}, {"r", N("Inradius"), "", "a/(2*tan(180/n))"},
          {"α", N("Interior angle"), "°", "(n-2)*180/n"}}},

        // ---- Geometry: solids ----
        {"cube", "geometry", N("Solids"), N("Cube"), "V = a³", "", "", {
            {"a", "a", N("Edge"), length, "2", P}},
         {{"V", N("Volume"), "", "a^3"}, {"S", N("Surface area"), "", "6*a^2"},
          {"d", N("Space diagonal"), "", "a*sqrt(3)"}}},
        {"cuboid", "geometry", N("Solids"), N("Cuboid"), "V = a·b·c", "", "", {
            {"a", "a", N("Length"), length, "4", P}, {"b", "b", N("Width"), length, "2", P},
            {"c", "c", N("Height"), length, "3", P}},
         {{"V", N("Volume"), "", "a*b*c"}, {"S", N("Surface area"), "", "2*(a*b+b*c+a*c)"},
          {"d", N("Space diagonal"), "", "sqrt(a^2+b^2+c^2)"}}},
        {"sphere", "geometry", N("Solids"), N("Sphere"), "V = 4/3·πr³", "", "", {
            {"r", "r", N("Radius"), length, "2", P}},
         {{"V", N("Volume"), "", "4/3*pi*r^3"}, {"S", N("Surface area"), "", "4*pi*r^2"},
          {"d", N("Diameter"), "", "2*r"}}},
        {"hemisphere", "geometry", N("Solids"), N("Hemisphere"), "V = 2/3·πr³", "", "", {
            {"r", "r", N("Radius"), length, "2", P}},
         {{"V", N("Volume"), "", "2/3*pi*r^3"}, {"S", N("Total surface area"), "", "3*pi*r^2"},
          {"S", N("Curved surface"), "", "2*pi*r^2"}}},
        {"cylinder", "geometry", N("Solids"), N("Cylinder"), "V = πr²h", "", "", {
            {"r", "r", N("Radius"), length, "1.5", P}, {"h", "h", N("Height"), length, "4", P}},
         {{"V", N("Volume"), "", "pi*r^2*h"}, {"S", N("Surface area"), "", "2*pi*r*(r+h)"},
          {"L", N("Lateral surface"), "", "2*pi*r*h"}}},
        {"cone", "geometry", N("Solids"), N("Cone"), "V = πr²h / 3", "", "", {
            {"r", "r", N("Radius"), length, "2", P}, {"h", "h", N("Height"), length, "4", P}},
         {{"V", N("Volume"), "", "pi*r^2*h/3"}, {"S", N("Surface area"), "", "pi*r*(r+sqrt(r^2+h^2))"},
          {"l", N("Slant height"), "", "sqrt(r^2+h^2)"}, {"L", N("Lateral surface"), "", "pi*r*sqrt(r^2+h^2)"}}},
        {"frustum", "geometry", N("Solids"), N("Cone frustum"), "V = πh(R² + Rr + r²) / 3", "", "", {
            {"rb", "R", N("Bottom radius"), length, "3", P}, {"rt", "r", N("Top radius"), length, "1.5", P},
            {"h", "h", N("Height"), length, "3", P}},
         {{"V", N("Volume"), "", "pi*h*(rb^2+rb*rt+rt^2)/3"},
          {"S", N("Surface area"), "", "pi*(rb+rt)*sqrt(h^2+(rb-rt)^2) + pi*(rb^2+rt^2)"},
          {"l", N("Slant height"), "", "sqrt(h^2+(rb-rt)^2)"}}},
        {"pyramid", "geometry", N("Solids"), N("Square pyramid"), "V = a²h / 3", "", "", {
            {"a", "a", N("Base edge"), length, "4", P}, {"h", "h", N("Height"), length, "3", P}},
         {{"V", N("Volume"), "", "a^2*h/3"}, {"S", N("Surface area"), "", "a^2 + 2*a*sqrt(h^2+(a/2)^2)"},
          {"s", N("Slant height"), "", "sqrt(h^2+(a/2)^2)"}, {"l", N("Lateral edge"), "", "sqrt(h^2+a^2/2)"}}},
        {"tetrahedron", "geometry", N("Solids"), N("Regular tetrahedron"), "V = a³ / (6√2)", "", "", {
            {"a", "a", N("Edge"), length, "3", P}},
         {{"V", N("Volume"), "", "a^3/(6*sqrt(2))"}, {"S", N("Surface area"), "", "sqrt(3)*a^2"},
          {"h", N("Height"), "", "a*sqrt(2/3)"}}},
        {"prism", "geometry", N("Solids"), N("Triangular prism"), "V = √3/4 · a² · L", "", "", {
            {"a", "a", N("Triangle side"), length, "2", P}, {"L", "L", N("Length"), length, "5", P}},
         {{"V", N("Volume"), "", "sqrt(3)/4*a^2*L"}, {"S", N("Surface area"), "", "sqrt(3)/2*a^2 + 3*a*L"}}},
        {"torus", "geometry", N("Solids"), N("Torus"), "V = 2π²Rr²", "", "", {
            {"rmaj", "R", N("Major radius"), length, "3", P}, {"rmin", "r", N("Tube radius"), length, "1", P}},
         {{"V", N("Volume"), "", "2*pi^2*rmaj*rmin^2"}, {"S", N("Surface area"), "", "4*pi^2*rmaj*rmin"}}},

        // ---- Geometry: theorems and coordinates ----
        {"pythagorean", "geometry", N("Theorems and coordinates"), N("Pythagorean theorem"), "a² + b² = c²",
         "c^2 = a^2 + b^2", "c", {
            {"a", "a", N("Leg a"), length, "3", P}, {"b", "b", N("Leg b"), length, "4", P},
            {"c", "c", N("Hypotenuse"), length, "5", P}},
         {{"α", N("Angle opposite a"), "°", "asin(a/c)"}, {"β", N("Angle opposite b"), "°", "asin(b/c)"},
          {"A", N("Area"), "", "a*b/2"}, {"P", N("Perimeter"), "", "a+b+c"}}},
        {"distance", "geometry", N("Theorems and coordinates"), N("Distance between points"),
         "d = √(Δx² + Δy² + Δz²)", "", "", {
            {"ax", "x₁", N("Point A, x"), length, "1", S}, {"ay", "y₁", N("Point A, y"), length, "2", S},
            {"az", "z₁", N("Point A, z"), length, "0", S}, {"bx", "x₂", N("Point B, x"), length, "4", S},
            {"by", "y₂", N("Point B, y"), length, "6", S}, {"bz", "z₂", N("Point B, z"), length, "3", S}},
         {{"d", N("Distance"), "", "sqrt((bx-ax)^2+(by-ay)^2+(bz-az)^2)"},
          {"d_xy", N("Distance in the xy-plane"), "", "sqrt((bx-ax)^2+(by-ay)^2)"},
          {"Mx", N("Midpoint x"), "", "(ax+bx)/2"}, {"My", N("Midpoint y"), "", "(ay+by)/2"},
          {"Mz", N("Midpoint z"), "", "(az+bz)/2"}}},

        // ---- Physics: motion ----
        {"acceleration", "physics", N("Motion"), N("Acceleration"), "a = (v − v₀) / t", "a = (v - u)/t", "a", {
            {"a", "a", N("Acceleration"), "m/s²", "5", S}, {"v", "v", N("Final velocity"), "m/s", "25", S},
            {"u", "v₀", N("Initial velocity"), "m/s", "5", S}, {"t", "t", N("Time"), "s", "4", P}},
         {{"s", N("Distance covered"), "m", "(u+v)/2*t"}}, true},
        {"velocity", "physics", N("Motion"), N("Velocity"), "v = d / t", "v = d/t", "v", {
            {"v", "v", N("Velocity"), "m/s", "25", S}, {"d", "d", N("Distance"), "m", "100", S},
            {"t", "t", N("Time"), "s", "4", P}},
         {{"v", N("Velocity"), "km/h", "d/t*3.6"}}, true},
        {"displacement", "physics", N("Motion"), N("Displacement"), "s = v₀t + ½at²", "s = u*t + 0.5*a*t^2", "s", {
            {"s", "s", N("Displacement"), "m", "40", S}, {"u", "v₀", N("Initial velocity"), "m/s", "3", S},
            {"t", "t", N("Time"), "s", "5", P}, {"a", "a", N("Acceleration"), "m/s²", "2", S}},
         {{"v", N("Final velocity"), "m/s", "u + a*t"}}, true},
        {"freefall", "physics", N("Motion"), N("Free fall"), "h = ½gt²", "h = 0.5*g*t^2", "h", {
            {"h", "h", N("Height"), "m", "20", P}, {"g", "g", N("Gravity"), "m/s²", g0, P},
            {"t", "t", N("Fall time"), "s", "2", P}},
         {{"v", N("Impact speed"), "m/s", "g*t"}, {"v", N("Impact speed"), "km/h", "g*t*3.6"}}, true},
        {"magnitude", "physics", N("Motion"), N("Magnitude of acceleration"), "|a| = √(aₓ² + a_y² + a_z²)",
         "am = sqrt(ax^2 + ay^2 + az^2)", "am", {
            {"am", "|a|", N("Magnitude"), "m/s²", "7", P}, {"ax", "aₓ", N("x component"), "m/s²", "3", S},
            {"ay", "a_y", N("y component"), "m/s²", "2", S}, {"az", "a_z", N("z component"), "m/s²", "6", S}},
         {{"θ", N("Angle from the xy-plane"), "°", "asin(az/sqrt(ax^2+ay^2+az^2))"}}},

        // ---- Physics: forces ----
        {"force", "physics", N("Forces"), N("Force"), "F = m·a", "F = m*a", "F", {
            {"F", "F", N("Force"), "N", "50", S}, {"m", "m", N("Mass"), "kg", "10", P},
            {"a", "a", N("Acceleration"), "m/s²", "5", S}},
         {{"F", N("Force"), "kgf", "m*a/9.80665"}}, true},
        {"newton", "physics", N("Forces"), N("Newton's second law"), "F₁ − F₂ = m·a", "Fp - Fr = m*a", "a", {
            {"Fp", "F₁", N("Pushing force"), "N", "120", P}, {"Fr", "F₂", N("Opposing force"), "N", "40", P},
            {"m", "m", N("Mass"), "kg", "20", P}, {"a", "a", N("Acceleration"), "m/s²", "4", S}},
         {{"ΣF", N("Net force"), "N", "Fp - Fr"}}, true},
        {"friction", "physics", N("Forces"), N("Friction"), "F = μN", "Ff = mu*N", "Ff", {
            {"Ff", "F", N("Friction force"), "N", "29.4", P}, {"mu", "μ", N("Friction coefficient"), "", "0.3", P},
            {"N", "N", N("Normal force"), "N", "98", P}},
         {{"m", N("Mass on a level floor"), "kg", "N/9.80665"}}},
        {"normal", "physics", N("Forces"), N("Normal force"), "N = m·g·cos θ", "N = m*g*cos(th)", "N", {
            {"N", "N", N("Normal force"), "N", "84.9", P}, {"m", "m", N("Mass"), "kg", "10", P},
            {"g", "g", N("Gravity"), "m/s²", g0, P}, {"th", "θ", N("Slope angle"), "°", "30", A}},
         {{"F∥", N("Force along the slope"), "N", "m*g*sin(th)"}, {"W", N("Weight"), "N", "m*g"}}},
        {"gravitation", "physics", N("Forces"), N("Gravitational force"), "F = G·m₁m₂ / r²",
         "F = 6.6743*10^(-11)*ma*mb/r^2", "F", {
            {"F", "F", N("Force"), "N", "1", P}, {"ma", "m₁", N("First mass"), "kg", "5.972*10^24", P},
            {"mb", "m₂", N("Second mass"), "kg", "7.348*10^22", P},
            {"r", "r", N("Distance between centers"), "m", "3.844*10^8", P}},
         {{"g", N("Acceleration of m₁ toward m₂"), "m/s²", "6.6743*10^(-11)*mb/r^2"}}},
        {"drag", "physics", N("Forces"), N("Drag equation"), "F = ½ρv²C_dA", "Fd = 0.5*rho*v^2*Cd*A", "Fd", {
            {"Fd", "F_d", N("Drag force"), "N", "300", P}, {"rho", "ρ", N("Fluid density"), "kg/m³", "1.225", P},
            {"v", "v", N("Speed"), "m/s", "30", P}, {"Cd", "C_d", N("Drag coefficient"), "", "0.3", P},
            {"A", "A", N("Frontal area"), "m²", "2.2", P}},
         {{"P", N("Power to overcome drag"), "W", "0.5*rho*v^3*Cd*A"}}},
        {"buoyancy", "physics", N("Forces"), N("Buoyancy"), "F = ρ·V·g", "Fb = rho*V*g", "Fb", {
            {"Fb", "F_b", N("Buoyant force"), "N", "9.8", P}, {"rho", "ρ", N("Fluid density"), "kg/m³", "1000", P},
            {"V", "V", N("Submerged volume"), "m³", "0.001", P}, {"g", "g", N("Gravity"), "m/s²", g0, P}},
         {{"m", N("Mass it can hold up"), "kg", "rho*V"}}},

        // ---- Physics: energy and momentum ----
        {"kinetic", "physics", N("Energy and momentum"), N("Kinetic energy"), "E = ½mv²", "K = 0.5*m*v^2", "K", {
            {"K", "E_k", N("Kinetic energy"), "J", "1000", P}, {"m", "m", N("Mass"), "kg", "20", P},
            {"v", "v", N("Speed"), "m/s", "10", P}},
         {{"p", N("Momentum"), "kg·m/s", "m*v"}}, true},
        {"potential", "physics", N("Energy and momentum"), N("Potential energy"), "E = m·g·h", "U = m*g*h", "U", {
            {"U", "E_p", N("Potential energy"), "J", "980", P}, {"m", "m", N("Mass"), "kg", "10", P},
            {"g", "g", N("Gravity"), "m/s²", g0, P}, {"h", "h", N("Height"), "m", "10", S}},
         {{"v", N("Speed after falling h"), "m/s", "sqrt(2*g*h)"}}, true},
        {"work", "physics", N("Energy and momentum"), N("Work"), "W = F·d·cos θ", "W = F*d*cos(th)", "W", {
            {"W", "W", N("Work"), "J", "433", S}, {"F", "F", N("Force"), "N", "50", P},
            {"d", "d", N("Distance"), "m", "10", P}, {"th", "θ", N("Angle between force and motion"), "°", "30", A}},
         {{"F·cos θ", N("Force along the motion"), "N", "F*cos(th)"}}, true},
        {"impulse", "physics", N("Energy and momentum"), N("Impulse and momentum"), "F·t = m(v − v₀)",
         "F*t = m*(v - u)", "F", {
            {"F", "F", N("Average force"), "N", "300", S}, {"t", "t", N("Contact time"), "s", "0.1", P},
            {"m", "m", N("Mass"), "kg", "1.5", P}, {"v", "v", N("Final velocity"), "m/s", "20", S},
            {"u", "v₀", N("Initial velocity"), "m/s", "0", S}},
         {{"J", N("Impulse"), "N·s", "F*t"}, {"p", N("Final momentum"), "kg·m/s", "m*v"}}, true},

        // ---- Physics: rotation and oscillation ----
        {"angular", "physics", N("Rotation and oscillation"), N("Angular velocity"), "ω = Δφ / t", "w = ph/t", "w", {
            {"w", "ω", N("Angular velocity"), "rad/s", "3.14", S}, {"ph", "Δφ", N("Angle turned"), "rad", "6.2832", S},
            {"t", "t", N("Time"), "s", "2", P}},
         {{"n", N("Rotation speed"), "rpm", "ph/t*60/(2*pi)"}, {"f", N("Frequency"), "Hz", "ph/t/(2*pi)"},
          {"T", N("Period"), "s", "2*pi*t/ph"}}, true},
        {"inertia", "physics", N("Rotation and oscillation"), N("Moment of inertia (solid disc)"), "I = ½mr²",
         "I = 0.5*m*r^2", "I", {
            {"I", "I", N("Moment of inertia"), "kg·m²", "1", P}, {"m", "m", N("Mass"), "kg", "8", P},
            {"r", "r", N("Radius"), "m", "0.5", P}},
         {{"I", N("Same mass as a thin ring"), "kg·m²", "m*r^2"},
          {"I", N("Same mass as a solid sphere"), "kg·m²", "0.4*m*r^2"}}, true},
        {"rotational", "physics", N("Rotation and oscillation"), N("Rotational kinetic energy"), "E = ½Iω²",
         "K = 0.5*I*w^2", "K", {
            {"K", "E", N("Rotational energy"), "J", "50", P}, {"I", "I", N("Moment of inertia"), "kg·m²", "1", P},
            {"w", "ω", N("Angular velocity"), "rad/s", "10", P}},
         {{"n", N("Rotation speed"), "rpm", "w*60/(2*pi)"}, {"L", N("Angular momentum"), "kg·m²/s", "I*w"}}, true},
        {"pendulum", "physics", N("Rotation and oscillation"), N("Pendulum period"), "T = 2π√(L / g)",
         "T = 2*pi*sqrt(L/g)", "T", {
            {"T", "T", N("Period"), "s", "2", P}, {"L", "L", N("Length"), "m", "1", P},
            {"g", "g", N("Gravity"), "m/s²", g0, P}},
         {{"f", N("Frequency"), "Hz", "1/(2*pi*sqrt(L/g))"}}, true},
        {"reduced", "physics", N("Rotation and oscillation"), N("Reduced mass"), "μ = m₁m₂ / (m₁ + m₂)",
         "mr = ma*mb/(ma + mb)", "mr", {
            {"mr", "μ", N("Reduced mass"), "kg", "1.5", P}, {"ma", "m₁", N("First mass"), "kg", "2", P},
            {"mb", "m₂", N("Second mass"), "kg", "6", P}},
         {{"x", N("Center of mass from m₁, as a share of the distance"), "", "mb/(ma+mb)"}}, true},

        // ---- Physics: fluids ----
        {"density", "physics", N("Fluids"), N("Density"), "ρ = m / V", "rho = m/V", "rho", {
            {"rho", "ρ", N("Density"), "kg/m³", "1000", P}, {"m", "m", N("Mass"), "kg", "2", P},
            {"V", "V", N("Volume"), "m³", "0.002", P}},
         {{"d", N("Relative to water"), "", "m/V/1000"}, {"ρ", N("Density"), "g/cm³", "m/V/1000"}}},
        {"pressure", "physics", N("Fluids"), N("Pressure"), "P = F / A", "P = F/A", "P", {
            {"P", "P", N("Pressure"), "Pa", "1000", P}, {"F", "F", N("Force"), "N", "500", P},
            {"A", "A", N("Area"), "m²", "0.5", P}},
         {{"P", N("Pressure"), "bar", "F/A/100000"}, {"P", N("Pressure"), "atm", "F/A/101325"}}},
        {"hydrostatic", "physics", N("Fluids"), N("Hydrostatic pressure"), "P = P₀ + ρgh", "P = Pz + rho*g*h", "P", {
            {"P", "P", N("Pressure at depth"), "Pa", "199391", P}, {"Pz", "P₀", N("Surface pressure"), "Pa", "101325", P},
            {"rho", "ρ", N("Fluid density"), "kg/m³", "1000", P}, {"g", "g", N("Gravity"), "m/s²", g0, P},
            {"h", "h", N("Depth"), "m", "10", P}},
         {{"P − P₀", N("Gauge pressure"), "Pa", "rho*g*h"}, {"P", N("Pressure"), "atm", "(Pz + rho*g*h)/101325"}}},
        {"hydraulic", "physics", N("Fluids"), N("Hydraulic press"), "F₁ / A₁ = F₂ / A₂", "Fs/As = Fl/Al", "Fl", {
            {"Fs", "F₁", N("Small piston force"), "N", "100", P}, {"As", "A₁", N("Small piston area"), "m²", "0.01", P},
            {"Fl", "F₂", N("Large piston force"), "N", "2000", P}, {"Al", "A₂", N("Large piston area"), "m²", "0.2", P}},
         {{"P", N("Fluid pressure"), "Pa", "Fs/As"}, {"k", N("Force multiplication"), "×", "Al/As"}}},
        {"bernoulli", "physics", N("Fluids"), N("Bernoulli equation"), "P₁ + ½ρv₁² + ρgh₁ = P₂ + ½ρv₂² + ρgh₂",
         "Pa + 0.5*rho*va^2 + rho*g*ha = Pb + 0.5*rho*vb^2 + rho*g*hb", "Pb", {
            {"Pa", "P₁", N("Pressure at 1"), "Pa", "200000", P}, {"va", "v₁", N("Speed at 1"), "m/s", "2", P},
            {"ha", "h₁", N("Height at 1"), "m", "0", S}, {"Pb", "P₂", N("Pressure at 2"), "Pa", "150000", P},
            {"vb", "v₂", N("Speed at 2"), "m/s", "6", P}, {"hb", "h₂", N("Height at 2"), "m", "3", S},
            {"rho", "ρ", N("Fluid density"), "kg/m³", "1000", P}, {"g", "g", N("Gravity"), "m/s²", g0, P}},
         {{"ΔP", N("Pressure drop"), "Pa", "Pa - Pb"}}, true},
        {"pipeflow", "physics", N("Fluids"), N("Cylindrical pipe flow rate"), "Q = π(d/2)²·v", "Q = pi*(d/2)^2*v", "Q", {
            {"Q", "Q", N("Flow rate"), "m³/s", "0.01", P}, {"d", "d", N("Pipe diameter"), "m", "0.1", P},
            {"v", "v", N("Flow speed"), "m/s", "1.27", P}},
         {{"Q", N("Flow rate"), "L/min", "pi*(d/2)^2*v*60000"}}, true},
        {"hydraulicradius", "physics", N("Fluids"), N("Hydraulic radius (full pipe)"), "R = A / P = d / 4",
         "R = d/4", "R", {
            {"R", "R", N("Hydraulic radius"), "m", "0.05", P}, {"d", "d", N("Pipe diameter"), "m", "0.2", P}},
         {{"A", N("Flow area"), "m²", "pi*d^2/4"}, {"P", N("Wetted perimeter"), "m", "pi*d"}}},
        {"froude", "physics", N("Fluids"), N("Froude number"), "Fr = v / √(g·L)", "Fr = v/sqrt(g*L)", "Fr", {
            {"Fr", "Fr", N("Froude number"), "", "0.5", P}, {"v", "v", N("Flow speed"), "m/s", "2", P},
            {"g", "g", N("Gravity"), "m/s²", g0, P}, {"L", "L", N("Depth or length"), "m", "1.5", P}},
         {{"c", N("Wave speed √(gL)"), "m/s", "sqrt(g*L)"}}, true},
        {"knudsen", "physics", N("Fluids"), N("Knudsen number"), "Kn = λ / L", "Kn = lam/L", "Kn", {
            {"Kn", "Kn", N("Knudsen number"), "", "0.001", P}, {"lam", "λ", N("Mean free path"), "m", "6.8*10^(-8)", P},
            {"L", "L", N("Length scale"), "m", "0.001", P}},
         {}},
        {"mach", "physics", N("Fluids"), N("Mach number"), "M = v / c", "M = v/a", "M", {
            {"M", "M", N("Mach number"), "", "2", P}, {"v", "v", N("Speed"), "m/s", "686", P},
            {"a", "c", N("Speed of sound"), "m/s", "343", P}},
         {{"v", N("Speed"), "km/h", "v*3.6"}, {"μ", N("Mach cone half-angle"), "°", "asin(a/v)"}}},

        // ---- Physics: optics ----
        {"refraction", "physics", N("Optics"), N("Index of refraction"), "n = c / v", "n = 299792458/v", "n", {
            {"n", "n", N("Refractive index"), "", "1.5", P}, {"v", "v", N("Speed of light in the medium"), "m/s", "199861639", P}},
         {{"β", N("Refraction angle for 45° from air"), "°", "asin(sin(45)*v/299792458)"},
          {"θc", N("Critical angle"), "°", "asin(v/299792458)"}}},
        {"brewster", "physics", N("Optics"), N("Brewster's angle"), "θ = arctan(n₂ / n₁)", "th = atan(nb/na)", "th", {
            {"th", "θ_B", N("Brewster's angle"), "°", "56.3", A}, {"na", "n₁", N("Index of the first medium"), "", "1", P},
            {"nb", "n₂", N("Index of the second medium"), "", "1.5", P}},
         {{"θt", N("Refraction angle"), "°", "90 - atan(nb/na)"}}},
        {"malus", "physics", N("Optics"), N("Malus's law"), "I = I₀·cos²θ", "I = Iz*cos(th)^2", "I", {
            {"I", "I", N("Transmitted intensity"), "W/m²", "75", P}, {"Iz", "I₀", N("Incoming intensity"), "W/m²", "100", P},
            {"th", "θ", N("Angle between polarizers"), "°", "30", A}},
         {{"I / I₀", N("Share let through"), "%", "cos(th)^2*100"}}, true},
        {"resolution", "physics", N("Optics"), N("Angular resolution"), "θ = 1.22·λ / D", "th = 1.22*lam/D", "th", {
            {"th", "θ", N("Smallest angle resolved"), "rad", "0.0000067", P},
            {"lam", "λ", N("Wavelength"), "m", "5.5*10^(-7)", P}, {"D", "D", N("Aperture diameter"), "m", "0.1", P}},
         {{"θ", N("Smallest angle resolved"), "″", "1.22*lam/D*206264.806"}}},
        {"aperture", "physics", N("Optics"), N("Aperture area"), "A = π(D / 2)²", "A = pi*(D/2)^2", "A", {
            {"A", "A", N("Aperture area"), "m²", "0.00785", P}, {"D", "D", N("Aperture diameter"), "m", "0.1", P}},
         {{"k", N("Light gathered, compared with a 7 mm eye"), "×", "(D/0.007)^2"}}},

        // ---- Physics: materials ----
        {"stress", "physics", N("Materials"), N("Stress"), "σ = F / A", "sig = F/A", "sig", {
            {"sig", "σ", N("Stress"), "Pa", "100000000", S}, {"F", "F", N("Force"), "N", "10000", S},
            {"A", "A", N("Cross-section area"), "m²", "0.0001", P}},
         {{"σ", N("Stress"), "MPa", "F/A/1000000"}}},
        {"strain", "physics", N("Materials"), N("Strain"), "ε = ΔL / L₀", "eps = dL/L", "eps", {
            {"eps", "ε", N("Strain"), "", "0.001", S}, {"dL", "ΔL", N("Change in length"), "m", "0.002", S},
            {"L", "L₀", N("Original length"), "m", "2", P}},
         {{"ε", N("Strain"), "%", "dL/L*100"}}},
        {"poisson", "physics", N("Materials"), N("Poisson's ratio"), "ν = −ε_trans / ε_axial", "nu = -et/ea", "nu", {
            {"nu", "ν", N("Poisson's ratio"), "", "0.3", S}, {"et", "ε_t", N("Transverse strain"), "", "-0.0003", S},
            {"ea", "ε_a", N("Axial strain"), "", "0.001", S}},
         {}},

        // ---- Physics: electricity ----
        {"ohm", "physics", N("Electricity"), N("Ohm's law"), "V = I·R", "V = I*R", "V", {
            {"V", "V", N("Voltage"), "V", "12", S}, {"I", "I", N("Current"), "A", "2", S},
            {"R", "R", N("Resistance"), "Ω", "6", P}},
         {{"P", N("Power"), "W", "I^2*R"}}, true},
        {"power", "physics", N("Electricity"), N("Electric power"), "P = V·I", "P = V*I", "P", {
            {"P", "P", N("Power"), "W", "24", S}, {"V", "V", N("Voltage"), "V", "12", S},
            {"I", "I", N("Current"), "A", "2", S}},
         {{"R", N("Resistance"), "Ω", "V/I"}, {"E", N("Energy in one hour"), "kWh", "V*I/1000"}}, true},
        {"resistivity", "physics", N("Electricity"), N("Resistance of a wire"), "R = ρ·L / A", "R = rho*L/A", "R", {
            {"R", "R", N("Resistance"), "Ω", "0.0172", P}, {"rho", "ρ", N("Resistivity"), "Ω·m", "1.72*10^(-8)", P},
            {"L", "L", N("Length"), "m", "1", P}, {"A", "A", N("Cross-section area"), "m²", "10^(-6)", P}},
         {{"G", N("Conductance"), "S", "A/(rho*L)"}}, true},
        {"series", "physics", N("Electricity"), N("Resistors in series"), "R = R₁ + R₂ + R₃", "R = ra + rb + rc", "R", {
            {"R", "R", N("Total resistance"), "Ω", "60", P}, {"ra", "R₁", N("First resistor"), "Ω", "10", P},
            {"rb", "R₂", N("Second resistor"), "Ω", "20", P}, {"rc", "R₃", N("Third resistor"), "Ω", "30", P}},
         {}, true},
        {"parallel", "physics", N("Electricity"), N("Resistors in parallel"), "1/R = 1/R₁ + 1/R₂",
         "1/R = 1/ra + 1/rb", "R", {
            {"R", "R", N("Total resistance"), "Ω", "6.6667", P}, {"ra", "R₁", N("First resistor"), "Ω", "10", P},
            {"rb", "R₂", N("Second resistor"), "Ω", "20", P}},
         {{"k", N("Share of the current through R₁"), "%", "rb/(ra+rb)*100"}}, true},
        {"charge", "physics", N("Electricity"), N("Electric charge"), "Q = I·t", "Q = I*t", "Q", {
            {"Q", "Q", N("Charge"), "C", "10", S}, {"I", "I", N("Current"), "A", "2", S},
            {"t", "t", N("Time"), "s", "5", P}},
         {{"n", N("Electrons passed"), "", "abs(I*t)/1.602176634*10^19"}}, true},
        {"joule", "physics", N("Electricity"), N("Joule heating"), "Q = I²·R·t", "Q = I^2*R*t", "Q", {
            {"Q", "Q", N("Heat"), "J", "1200", P}, {"I", "I", N("Current"), "A", "2", P},
            {"R", "R", N("Resistance"), "Ω", "10", P}, {"t", "t", N("Time"), "s", "30", P}},
         {{"P", N("Power"), "W", "I^2*R"}}, true},
        {"coulomb", "physics", N("Electricity"), N("Coulomb's law"), "F = k·q₁q₂ / r²",
         "F = 8.9875517923*10^9*qa*qb/r^2", "F", {
            {"F", "F", N("Force (negative pulls together)"), "N", "-1.8", S},
            {"qa", "q₁", N("First charge"), "C", "10^(-6)", S}, {"qb", "q₂", N("Second charge"), "C", "-2*10^(-6)", S},
            {"r", "r", N("Distance"), "m", "0.1", P}},
         {}},
        {"efield", "physics", N("Electricity"), N("Electric field of a charge"), "E = k·q / r²",
         "E = 8.9875517923*10^9*q/r^2", "E", {
            {"E", "E", N("Field strength"), "N/C", "898755", P}, {"q", "q", N("Charge"), "C", "10^(-6)", P},
            {"r", "r", N("Distance"), "m", "0.1", P}},
         {{"V", N("Potential"), "V", "8.9875517923*10^9*q/r"}}},
        {"capacitance", "physics", N("Electricity"), N("Parallel-plate capacitor"), "C = ε₀εᵣ·A / d",
         "C = 8.8541878128*10^(-12)*er*A/d", "C", {
            {"C", "C", N("Capacitance"), "F", "8.85*10^(-11)", P}, {"er", "εᵣ", N("Relative permittivity"), "", "1", P},
            {"A", "A", N("Plate area"), "m²", "0.01", P}, {"d", "d", N("Gap between plates"), "m", "0.001", P}},
         {{"pF", N("Capacitance"), "pF", "8.8541878128*er*A/d"}}},
        {"capenergy", "physics", N("Electricity"), N("Energy in a capacitor"), "E = ½·C·V²", "U = 0.5*C*V^2", "U", {
            {"U", "E", N("Stored energy"), "J", "0.00125", P}, {"C", "C", N("Capacitance"), "F", "10^(-4)", P},
            {"V", "V", N("Voltage"), "V", "5", P}},
         {{"Q", N("Charge"), "C", "C*V"}}},
        {"rc", "physics", N("Electricity"), N("RC time constant"), "τ = R·C", "tc = R*C", "tc", {
            {"tc", "τ", N("Time constant"), "s", "0.1", P}, {"R", "R", N("Resistance"), "Ω", "1000", P},
            {"C", "C", N("Capacitance"), "F", "10^(-4)", P}},
         {{"t", N("Time to charge to 99%"), "s", "R*C*ln(100)"}, {"f", N("Cutoff frequency"), "Hz", "1/(2*pi*R*C)"}}, true},

        // ---- Physics: magnetism ----
        {"lorentz", "physics", N("Magnetism"), N("Magnetic force on a charge"), "F = q·v·B·sin θ",
         "F = q*v*B*sin(th)", "F", {
            {"F", "F", N("Force"), "N", "1.4*10^(-13)", P}, {"q", "q", N("Charge"), "C", "1.602176634*10^(-19)", P},
            {"v", "v", N("Speed"), "m/s", "10^6", P}, {"B", "B", N("Magnetic field"), "T", "1", P},
            {"th", "θ", N("Angle between velocity and field"), "°", "60", A}},
         {}, true},
        {"wireforce", "physics", N("Magnetism"), N("Force on a wire in a field"), "F = B·I·L·sin θ",
         "F = B*I*L*sin(th)", "F", {
            {"F", "F", N("Force"), "N", "0.866", P}, {"B", "B", N("Magnetic field"), "T", "0.5", P},
            {"I", "I", N("Current"), "A", "2", P}, {"L", "L", N("Wire length in the field"), "m", "1", P},
            {"th", "θ", N("Angle between wire and field"), "°", "60", A}},
         {}, true},
        {"longwire", "physics", N("Magnetism"), N("Field around a long wire"), "B = μ₀·I / (2πr)",
         "B = 1.25663706212*10^(-6)*I/(2*pi*r)", "B", {
            {"B", "B", N("Magnetic field"), "T", "0.00004", P}, {"I", "I", N("Current"), "A", "10", P},
            {"r", "r", N("Distance from the wire"), "m", "0.05", P}},
         {{"G", N("Magnetic field"), "G", "1.25663706212*10^(-6)*I/(2*pi*r)*10000"}}, true},
        {"solenoid", "physics", N("Magnetism"), N("Field inside a solenoid"), "B = μ₀·N·I / L",
         "B = 1.25663706212*10^(-6)*N*I/L", "B", {
            {"B", "B", N("Magnetic field"), "T", "0.0126", P}, {"N", "N", N("Turns"), "", "500", P},
            {"I", "I", N("Current"), "A", "2", P}, {"L", "L", N("Coil length"), "m", "0.1", P}},
         {{"n", N("Turns per metre"), "1/m", "N/L"}}, true},
        {"cyclotron", "physics", N("Magnetism"), N("Orbit of a charge in a field"), "r = m·v / (q·B)",
         "r = m*v/(q*B)", "r", {
            {"r", "r", N("Orbit radius"), "m", "0.0057", P}, {"m", "m", N("Particle mass"), "kg", "9.1093837*10^(-31)", P},
            {"v", "v", N("Speed"), "m/s", "10^6", P}, {"q", "q", N("Charge"), "C", "1.602176634*10^(-19)", P},
            {"B", "B", N("Magnetic field"), "T", "0.001", P}},
         {{"T", N("Period"), "s", "2*pi*m/(q*B)"}, {"f", N("Cyclotron frequency"), "Hz", "q*B/(2*pi*m)"}}, true},
        {"flux", "physics", N("Magnetism"), N("Magnetic flux"), "Φ = B·A·cos θ", "fl = B*A*cos(th)", "fl", {
            {"fl", "Φ", N("Flux"), "Wb", "0.0433", P}, {"B", "B", N("Magnetic field"), "T", "0.5", P},
            {"A", "A", N("Loop area"), "m²", "0.1", P},
            {"th", "θ", N("Angle between the field and the loop's normal"), "°", "30", A}},
         {}, true},

        // ---- Physics: electromagnetic induction ----
        {"faraday", "physics", N("Electromagnetic induction"), N("Faraday's law"), "ε = N·ΔΦ / Δt",
         "em = N*df/t", "em", {
            {"em", "ε", N("Induced voltage"), "V", "5", S}, {"N", "N", N("Turns"), "", "100", P},
            {"df", "ΔΦ", N("Change in flux"), "Wb", "0.01", S}, {"t", "Δt", N("Time"), "s", "0.2", P}},
         {}, true},
        {"motional", "physics", N("Electromagnetic induction"), N("Motional EMF"), "ε = B·L·v", "em = B*L*v", "em", {
            {"em", "ε", N("Induced voltage"), "V", "1", S}, {"B", "B", N("Magnetic field"), "T", "0.5", P},
            {"L", "L", N("Rod length"), "m", "0.4", P}, {"v", "v", N("Rod speed"), "m/s", "5", S}},
         {}, true},
        {"generator", "physics", N("Electromagnetic induction"), N("AC generator"), "ε₀ = N·B·A·ω",
         "em = N*B*A*w", "em", {
            {"em", "ε₀", N("Peak voltage"), "V", "31.4", P}, {"N", "N", N("Turns"), "", "100", P},
            {"B", "B", N("Magnetic field"), "T", "0.1", P}, {"A", "A", N("Loop area"), "m²", "0.01", P},
            {"w", "ω", N("Angular velocity"), "rad/s", "314.16", P}},
         {{"Vr", N("Effective (RMS) voltage"), "V", "N*B*A*w/sqrt(2)"}, {"f", N("Frequency"), "Hz", "w/(2*pi)"}}, true},
        {"inductance", "physics", N("Electromagnetic induction"), N("Inductance of a solenoid"), "L = μ₀·N²·A / l",
         "L = 1.25663706212*10^(-6)*N^2*A/len", "L", {
            {"L", "L", N("Inductance"), "H", "0.00025", P}, {"N", "N", N("Turns"), "", "200", P},
            {"A", "A", N("Cross-section area"), "m²", "0.0005", P}, {"len", "l", N("Coil length"), "m", "0.1", P}},
         {}, true},
        {"indenergy", "physics", N("Electromagnetic induction"), N("Energy in an inductor"), "E = ½·L·I²",
         "U = 0.5*L*I^2", "U", {
            {"U", "E", N("Stored energy"), "J", "0.05", P}, {"L", "L", N("Inductance"), "H", "0.1", P},
            {"I", "I", N("Current"), "A", "1", P}},
         {}, true},
        {"transformer", "physics", N("Electromagnetic induction"), N("Transformer"), "V₂ / V₁ = N₂ / N₁",
         "vs/vp = ns/np", "vs", {
            {"vs", "V₂", N("Secondary voltage"), "V", "12", P}, {"vp", "V₁", N("Primary voltage"), "V", "230", P},
            {"ns", "N₂", N("Secondary turns"), "", "60", P}, {"np", "N₁", N("Primary turns"), "", "1150", P}},
         {{"k", N("Turns ratio N₁ : N₂"), "", "np/ns"}}},

        // ---- Physics: heat and thermodynamics ----
        {"idealgas", "physics", N("Heat and thermodynamics"), N("Ideal gas law"), "P·V = n·R·T",
         "P*V = n*8.314462618*T", "P", {
            {"P", "P", N("Pressure"), "Pa", "101325", P}, {"V", "V", N("Volume"), "m³", "0.0224", P},
            {"n", "n", N("Amount of gas"), "mol", "1", P}, {"T", "T", N("Temperature"), "K", "273.15", P}},
         {{"t", N("Temperature"), "°C", "T - 273.15"}, {"N", N("Molecules"), "", "n*6.02214076*10^23"}}, true},
        {"heat", "physics", N("Heat and thermodynamics"), N("Heating"), "Q = m·c·ΔT", "Q = m*c*dT", "Q", {
            {"Q", "Q", N("Heat"), "J", "41840", S}, {"m", "m", N("Mass"), "kg", "1", P},
            {"c", "c", N("Specific heat"), "J/(kg·K)", "4184", P}, {"dT", "ΔT", N("Temperature change"), "K", "10", S}},
         {{"kcal", N("Heat"), "kcal", "m*c*dT/4184"}}, true},
        {"latent", "physics", N("Heat and thermodynamics"), N("Melting and boiling"), "Q = m·L", "Q = m*Lh", "Q", {
            {"Q", "Q", N("Heat"), "J", "334000", P}, {"m", "m", N("Mass"), "kg", "1", P},
            {"Lh", "L", N("Specific latent heat"), "J/kg", "334000", P}},
         {}, true},
        {"expansion", "physics", N("Heat and thermodynamics"), N("Thermal expansion"), "ΔL = α·L₀·ΔT",
         "dL = al*Lz*dT", "dL", {
            {"dL", "ΔL", N("Change in length"), "m", "0.0012", S}, {"al", "α", N("Expansion coefficient"), "1/K", "1.2*10^(-5)", P},
            {"Lz", "L₀", N("Original length"), "m", "10", P}, {"dT", "ΔT", N("Temperature change"), "K", "10", S}},
         {}, true},
        {"carnot", "physics", N("Heat and thermodynamics"), N("Carnot efficiency"), "η = 1 − T_c / T_h",
         "eff = 1 - tc/th", "eff", {
            {"eff", "η", N("Efficiency"), "", "0.4", P}, {"tc", "T_c", N("Cold side temperature"), "K", "300", P},
            {"th", "T_h", N("Hot side temperature"), "K", "500", P}},
         {{"pc", N("Efficiency"), "%", "(1 - tc/th)*100"}}, true},
        {"radiation", "physics", N("Heat and thermodynamics"), N("Thermal radiation (Stefan–Boltzmann)"),
         "P = σ·A·T⁴", "P = 5.670374419*10^(-8)*A*T^4", "P", {
            {"P", "P", N("Radiated power"), "W", "459", P}, {"A", "A", N("Surface area"), "m²", "1", P},
            {"T", "T", N("Temperature"), "K", "300", P}},
         {{"lam", N("Peak wavelength (Wien)"), "m", "2.897771955*10^(-3)/T"}}, true},

        // ---- Physics: waves and sound ----
        {"wave", "physics", N("Waves and sound"), N("Wave speed"), "v = f·λ", "v = f*lam", "v", {
            {"v", "v", N("Wave speed"), "m/s", "343", P}, {"f", "f", N("Frequency"), "Hz", "440", P},
            {"lam", "λ", N("Wavelength"), "m", "0.78", P}},
         {{"T", N("Period"), "s", "1/f"}}, true},
        {"doppler", "physics", N("Waves and sound"), N("Doppler effect"), "f′ = f·(c + v_o) / (c − v_s)",
         "fo = f*(c + vo)/(c - vs)", "fo", {
            {"fo", "f′", N("Frequency heard"), "Hz", "480", P}, {"f", "f", N("Frequency sent"), "Hz", "440", P},
            {"c", "c", N("Speed of sound"), "m/s", "343", P}, {"vo", "v_o", N("Listener's speed toward the source"), "m/s", "0", S},
            {"vs", "v_s", N("Source's speed toward the listener"), "m/s", "30", S}},
         {}, true},
        {"soundlevel", "physics", N("Waves and sound"), N("Sound level"), "L = 10·lg(I / I₀)",
         "L = 10*lg(I/10^(-12))", "L", {
            {"L", "L", N("Sound level"), "dB", "60", S}, {"I", "I", N("Intensity"), "W/m²", "10^(-6)", P}},
         {}, true},
        {"string", "physics", N("Waves and sound"), N("Vibrating string"), "f = n·v / (2L)", "f = n*v/(2*L)", "f", {
            {"f", "f", N("Frequency"), "Hz", "110", P}, {"n", "n", N("Harmonic"), "", "1", P},
            {"v", "v", N("Wave speed on the string"), "m/s", "143", P}, {"L", "L", N("String length"), "m", "0.65", P}},
         {}, true},

        // ---- Physics: more oscillation ----
        {"hooke", "physics", N("Rotation and oscillation"), N("Hooke's law"), "F = k·x", "F = k*x", "F", {
            {"F", "F", N("Spring force"), "N", "20", S}, {"k", "k", N("Spring constant"), "N/m", "200", P},
            {"x", "x", N("Stretch"), "m", "0.1", S}},
         {{"E", N("Energy stored"), "J", "0.5*k*x^2"}}, true},
        {"spring", "physics", N("Rotation and oscillation"), N("Mass on a spring"), "T = 2π√(m / k)",
         "T = 2*pi*sqrt(m/k)", "T", {
            {"T", "T", N("Period"), "s", "0.44", P}, {"m", "m", N("Mass"), "kg", "1", P},
            {"k", "k", N("Spring constant"), "N/m", "200", P}},
         {{"f", N("Frequency"), "Hz", "sqrt(k/m)/(2*pi)"}}, true},

        // ---- Physics: nuclear ----
        {"halflife", "physics", N("Nuclear physics"), N("Radioactive decay"), "N = N₀·(½)^(t / T½)",
         "Nr = Nz*0.5^(t/hl)", "Nr", {
            {"Nr", "N", N("Nuclei left"), "", "250", P}, {"Nz", "N₀", N("Nuclei at the start"), "", "1000", P},
            {"t", "t", N("Time"), "s", "2", P}, {"hl", "T½", N("Half-life"), "s", "1", P}},
         {{"pc", N("Share left"), "%", "0.5^(t/hl)*100"}}, true},
        {"activity", "physics", N("Nuclear physics"), N("Activity"), "A = ln 2 · N / T½", "A = ln(2)*Nn/hl", "A", {
            {"A", "A", N("Activity"), "Bq", "6931", P}, {"Nn", "N", N("Nuclei"), "", "10^7", P},
            {"hl", "T½", N("Half-life"), "s", "1000", P}},
         {{"Ci", N("Activity"), "Ci", "ln(2)*Nn/hl/3.7/10^10"}}, true},
        {"decayconst", "physics", N("Nuclear physics"), N("Decay constant"), "λ = ln 2 / T½", "lam = ln(2)/hl", "lam", {
            {"lam", "λ", N("Decay constant"), "1/s", "0.000693", P}, {"hl", "T½", N("Half-life"), "s", "1000", P}},
         {{"τ", N("Mean lifetime"), "s", "hl/ln(2)"}}, true},

        // ---- Chemistry: amounts, solutions, acids and gases ----
        {"moles", "chemistry", N("Amount of substance"), N("Moles from mass"), "n = m / M", "n = m/mm", "n", {
            {"n", "n", N("Amount"), "mol", "0.5", P}, {"m", "m", N("Mass"), "g", "9.0075", P},
            {"mm", "M", N("Molar mass (number or formula, e.g. H2O)"), "g/mol", "H2O", P}},
         {{"N", N("Particles"), "", "n*6.02214076*10^23"}}},
        {"gasvolume", "chemistry", N("Amount of substance"), N("Gas volume at 0 °C and 1 atm"), "V = n·V_m",
         "V = n*22.414", "V", {
            {"V", "V", N("Volume"), "L", "22.414", P}, {"n", "n", N("Amount"), "mol", "1", P}},
         {}},
        {"molarity", "chemistry", N("Solutions"), N("Molar concentration"), "c = n / V", "c = n/V", "c", {
            {"c", "c", N("Concentration"), "mol/L", "0.5", P}, {"n", "n", N("Amount of solute"), "mol", "0.25", P},
            {"V", "V", N("Volume of solution"), "L", "0.5", P}},
         {}},
        {"massmolarity", "chemistry", N("Solutions"), N("Concentration from mass"), "c = m / (M·V)",
         "c = m/(mm*V)", "c", {
            {"c", "c", N("Concentration"), "mol/L", "0.5", P}, {"m", "m", N("Mass of solute"), "g", "29.22", P},
            {"mm", "M", N("Molar mass (number or formula, e.g. H2O)"), "g/mol", "NaCl", P},
            {"V", "V", N("Volume of solution"), "L", "1", P}},
         {}},
        {"dilution", "chemistry", N("Solutions"), N("Dilution"), "c₁·V₁ = c₂·V₂", "ca*va = cb*vb", "vb", {
            {"ca", "c₁", N("Starting concentration"), "mol/L", "2", P}, {"va", "V₁", N("Starting volume"), "L", "0.1", P},
            {"cb", "c₂", N("Final concentration"), "mol/L", "0.5", P}, {"vb", "V₂", N("Final volume"), "L", "0.4", P}},
         {{"w", N("Water to add"), "L", "ca*va/cb - va"}}},
        {"masspercent", "chemistry", N("Solutions"), N("Mass percentage"), "w = m_s / (m_s + m_w) · 100",
         "w = ms/(ms + mw)*100", "w", {
            {"w", "w", N("Mass percentage"), "%", "10", P}, {"ms", "m_s", N("Mass of solute"), "g", "10", P},
            {"mw", "m_w", N("Mass of solvent"), "g", "90", P}},
         {}},
        {"ph", "chemistry", N("Acids and bases"), N("pH from H⁺"), "pH = −lg[H⁺]", "pH = -lg(H)", "pH", {
            {"pH", "pH", N("pH"), "", "3", S}, {"H", "[H⁺]", N("Concentration of H⁺"), "mol/L", "0.001", P}},
         {{"pOH", N("pOH"), "", "14 + lg(H)"}, {"[OH⁻]", N("Concentration of OH⁻"), "mol/L", "10^(-14)/H"}}},
        {"poh", "chemistry", N("Acids and bases"), N("pH and pOH"), "pH + pOH = 14", "pH + pOH = 14", "pOH", {
            {"pH", "pH", N("pH"), "", "3", S}, {"pOH", "pOH", N("pOH"), "", "11", S}},
         {{"[H⁺]", N("Concentration of H⁺"), "mol/L", "10^(-pH)"}, {"[OH⁻]", N("Concentration of OH⁻"), "mol/L", "10^(-pOH)"}}},

        // ---- Physics: relativity, light and sound ----
        {"emc", "physics", N("Relativity, light and sound"), N("Mass–energy equivalence"), "E = mc²",
         "E = m*299792458^2", "E", {
            {"E", "E", N("Energy"), "J", "1", P}, {"m", "m", N("Mass"), "kg", "0.001", P}},
         {{"E", N("Energy"), "kWh", "m*299792458^2/3600000"}, {"E", N("TNT equivalent"), "t", "m*299792458^2/4.184/10^9"}}, true},
        {"contraction", "physics", N("Relativity, light and sound"), N("Length contraction"), "L = L₀·√(1 − v²/c²)",
         "L = Lz*sqrt(1 - (v/299792458)^2)", "L", {
            {"L", "L", N("Contracted length"), "m", "60", P}, {"Lz", "L₀", N("Length at rest"), "m", "100", P},
            {"v", "v", N("Speed"), "m/s", "0.8*299792458", P}},
         {{"γ", N("Lorentz factor"), "", "1/sqrt(1 - (v/299792458)^2)"}, {"β", N("Speed as a share of c"), "", "v/299792458"}}, true},
        {"lightning", "physics", N("Relativity, light and sound"), N("Lightning distance"), "d = v·t", "d = c*t", "d", {
            {"d", "d", N("Distance to the strike"), "m", "1715", P}, {"c", "v", N("Speed of sound"), "m/s", "343", P},
            {"t", "t", N("Seconds from flash to thunder"), "s", "5", P}},
         {{"d", N("Distance"), "km", "c*t/1000"}}, true},
    };
    return calculators;
}

const Calculator *find(const QString &id) {
    for (const Calculator &calculator : catalog()) {
        if (id == QLatin1String(calculator.id))
            return &calculator;
    }
    return nullptr;
}

QStringList variableIds(const Calculator &calculator) {
    QStringList ids;
    for (const Var &var : calculator.variables)
        ids << QString::fromLatin1(var.id);
    return ids;
}

// ---- Scenes ----

QVariantList v3(double x, double y, double z) { return {x, y, z}; }

const char *const blue = "#6fa8dc";
const char *const red = "#e5737f";
const char *const green = "#7fc8a9";
const char *const amber = "#e0b36c";
const char *const purple = "#c792ea";
const char *const grey = "#9aa3ad";
const char *const water = "#4f8fd6";

class Scene {
public:
    explicit Scene(const QString &accent) : m_accent(accent.isEmpty() ? QStringLiteral("#7aa2f7") : accent) {}

    QVariantList items;
    QString accent() const { return m_accent; }

    void box(double x, double y, double z, double w, double h, double d, const QString &color,
             double rotZ = 0, double alpha = 1, double rotY = 0) {
        QVariantMap item{{"type", "box"}, {"center", v3(x, y, z)}, {"size", v3(w, h, d)},
                         {"color", color}, {"rotZ", rotZ}, {"rotY", rotY}, {"alpha", alpha}};
        items.push_back(item);
    }
    void sphere(double x, double y, double z, double r, const QString &color, double alpha = 1, int detail = 10) {
        items.push_back(QVariantMap{{"type", "sphere"}, {"center", v3(x, y, z)}, {"radius", r},
                                    {"color", color}, {"alpha", alpha}, {"detail", detail}});
    }
    // A small dot, such as a particle or an electron, needs few faces.
    void dot(double x, double y, double z, double r, const QString &color) {
        sphere(x, y, z, r, color, 1, 4);
    }
    void cylinder(const QVariantList &from, const QVariantList &to, double r, const QString &color,
                  double alpha = 1, double r2 = -1) {
        QVariantMap item{{"type", "cylinder"}, {"from", from}, {"to", to}, {"radius", r},
                         {"color", color}, {"alpha", alpha}};
        if (r2 >= 0)
            item.insert(QStringLiteral("radius2"), r2);
        items.push_back(item);
    }
    void arrow(const QVariantList &from, const QVariantList &to, const QString &color, double radius = -1) {
        QVariantMap item{{"type", "arrow"}, {"from", from}, {"to", to}, {"color", color}};
        if (radius > 0)
            item.insert(QStringLiteral("radius"), radius);
        items.push_back(item);
    }
    void line(const QVariantList &from, const QVariantList &to, const QString &color = QString(),
              bool dashed = false, double width = 1.5) {
        QVariantMap item{{"type", "line"}, {"from", from}, {"to", to}, {"dashed", dashed}, {"width", width}};
        if (!color.isEmpty())
            item.insert(QStringLiteral("color"), color);
        items.push_back(item);
    }
    void label(const QVariantList &at, const QString &text, const QString &color = QString()) {
        QVariantMap item{{"type", "label"}, {"at", at}, {"text", text}};
        if (!color.isEmpty())
            item.insert(QStringLiteral("color"), color);
        items.push_back(item);
    }
    void grid(double y, double size, int cells = 8) {
        items.push_back(QVariantMap{{"type", "grid"}, {"center", v3(0, y, 0)}, {"size", size}, {"cells", cells}});
    }
    void mesh(const QVariantList &vertices, const QVariantList &faces, const QString &color, double alpha = 1) {
        items.push_back(QVariantMap{{"type", "mesh"}, {"vertices", vertices}, {"faces", faces},
                                    {"color", color}, {"alpha", alpha}});
    }
    // A wire or coil through the points, as open tubes.
    void tube(const std::vector<std::array<double, 3>> &points, double r, const QString &color, bool closed = false) {
        const int n = int(points.size());
        for (int i = 0; i + 1 < n + (closed ? 1 : 0); ++i) {
            const auto &a = points[i];
            const auto &b = points[(i + 1) % n];
            items.push_back(QVariantMap{{"type", "cylinder"}, {"from", v3(a[0], a[1], a[2])},
                                        {"to", v3(b[0], b[1], b[2])}, {"radius", r}, {"color", color},
                                        {"segments", 6}, {"caps", false}});
        }
    }
    void polyline(const std::vector<std::array<double, 3>> &points, const QString &color, bool closed = false,
                  bool dashed = false) {
        const int n = int(points.size());
        for (int i = 0; i + 1 < n + (closed ? 1 : 0); ++i) {
            const auto &a = points[i];
            const auto &b = points[(i + 1) % n];
            line(v3(a[0], a[1], a[2]), v3(b[0], b[1], b[2]), color, dashed, 1.3);
        }
    }

    // A flat shape in the floor plane (x, z) given as 2D points, raised into
    // a thin slab so it has an edge to light.
    void slab(const std::vector<std::pair<double, double>> &outline, double thickness, const QString &color,
              double y = 0) {
        QVariantList vertices, faces, top, bottom;
        const int n = int(outline.size());
        for (int i = 0; i < n; ++i) {
            vertices << QVariant(v3(outline[i].first, y, outline[i].second));
            vertices << QVariant(v3(outline[i].first, y + thickness, outline[i].second));
            bottom << 2 * i;
            top << 2 * i + 1;
        }
        faces << QVariant(bottom) << QVariant(top);
        for (int i = 0; i < n; ++i) {
            const int k = (i + 1) % n;
            faces << QVariant(QVariantList{2 * i, 2 * k, 2 * k + 1, 2 * i + 1});
        }
        mesh(vertices, faces, color);
    }
    // A solid whose cross-section in the (x, y) plane is the outline,
    // stretched along z from -depth/2 to depth/2.
    void extrude(const std::vector<std::pair<double, double>> &outline, double depth, const QString &color,
                 double alpha = 1) {
        QVariantList vertices, faces, front, back;
        const int n = int(outline.size());
        for (int i = 0; i < n; ++i) {
            vertices << QVariant(v3(outline[i].first, outline[i].second, -depth / 2));
            vertices << QVariant(v3(outline[i].first, outline[i].second, depth / 2));
            front << 2 * i;
            back << 2 * i + 1;
        }
        faces << QVariant(front) << QVariant(back);
        for (int i = 0; i < n; ++i) {
            const int k = (i + 1) % n;
            faces << QVariant(QVariantList{2 * i, 2 * k, 2 * k + 1, 2 * i + 1});
        }
        mesh(vertices, faces, color, alpha);
    }

private:
    QString m_accent;
};

double number(const QVariantMap &numbers, const char *id, double fallback) {
    bool ok = false;
    const double value = numbers.value(QString::fromLatin1(id)).toDouble(&ok);
    return ok && std::isfinite(value) ? value : fallback;
}

QString shortNumber(double value) {
    return Sciences::formatScience(value);
}

std::vector<std::pair<double, double>> circleOutline(double rx, double rz, int segments = 64) {
    std::vector<std::pair<double, double>> points;
    for (int i = 0; i < segments; ++i) {
        const double a = 2 * pi * i / segments;
        points.push_back({rx * std::cos(a), rz * std::sin(a)});
    }
    return points;
}

// A labelled measurement: a thin line between two points and its name in
// the middle.
void measure(Scene &s, const QVariantList &from, const QVariantList &to, const QString &text) {
    s.line(from, to, QString(), true, 1.2);
    s.label(v3((from[0].toDouble() + to[0].toDouble()) / 2, (from[1].toDouble() + to[1].toDouble()) / 2,
               (from[2].toDouble() + to[2].toDouble()) / 2), text);
}

void geometryScene(Scene &s, const QString &id, const QVariantMap &v) {
    const QString main = s.accent();
    const auto label = [](const char *name, double value) {
        return QStringLiteral("%1 = %2").arg(QString::fromUtf8(name), shortNumber(value));
    };

    if (id == QLatin1String("square") || id == QLatin1String("rectangle")) {
        const double a = std::max(1e-6, number(v, "a", 3));
        const double b = id == QLatin1String("square") ? a : std::max(1e-6, number(v, "b", 3));
        const double t = std::max(a, b) * 0.04;
        s.slab({{-a / 2, -b / 2}, {a / 2, -b / 2}, {a / 2, b / 2}, {-a / 2, b / 2}}, t, main);
        s.line(v3(-a / 2, t, -b / 2), v3(a / 2, t, b / 2), QString(), true);
        s.label(v3(0, t, b / 2 + std::max(a, b) * 0.08), label("a", a));
        if (id == QLatin1String("rectangle"))
            s.label(v3(a / 2 + std::max(a, b) * 0.1, t, 0), label("b", b));
    } else if (id == QLatin1String("triangle")) {
        const double a = number(v, "a", 5), b = number(v, "b", 6), c = number(v, "c", 7);
        const double cosA = (b * b + c * c - a * a) / (2 * b * c);
        if (!(std::fabs(cosA) <= 1))
            return;
        const double ax = 0, az = 0, bx = c, bz = 0;
        const double cx = b * cosA, cz = b * std::sqrt(1 - cosA * cosA);
        const double ox = (ax + bx + cx) / 3, oz = (az + bz + cz) / 3;
        const double t = std::max({a, b, c}) * 0.04;
        s.slab({{ax - ox, az - oz}, {bx - ox, bz - oz}, {cx - ox, cz - oz}}, t, main);
        s.label(v3((ax + bx) / 2 - ox, t, (az + bz) / 2 - oz - c * 0.08), label("c", c));
        s.label(v3((bx + cx) / 2 - ox + c * 0.06, t, (bz + cz) / 2 - oz), label("a", a));
        s.label(v3((ax + cx) / 2 - ox - c * 0.06, t, (az + cz) / 2 - oz), label("b", b));
        s.line(v3(cx - ox, t, cz - oz), v3(cx - ox, t, -oz), QString(), true);
    } else if (id == QLatin1String("circle") || id == QLatin1String("ellipse")) {
        const double a = std::max(1e-6, number(v, id == QLatin1String("circle") ? "r" : "a", 2));
        const double b = id == QLatin1String("circle") ? a : std::max(1e-6, number(v, "b", 1));
        const double t = std::max(a, b) * 0.04;
        s.slab(circleOutline(a, b), t, main);
        s.line(v3(0, t * 1.05, 0), v3(a, t * 1.05, 0), QString(), false, 2);
        s.label(v3(a / 2, t, -std::max(a, b) * 0.08), label(id == QLatin1String("circle") ? "r" : "a", a));
        if (id == QLatin1String("ellipse")) {
            s.line(v3(0, t * 1.05, 0), v3(0, t * 1.05, b), QString(), false, 2);
            s.label(v3(-a * 0.12, t, b / 2), label("b", b));
        }
    } else if (id == QLatin1String("trapezoid")) {
        const double a = number(v, "a", 6), b = number(v, "b", 3), h = number(v, "h", 2.5);
        const double t = std::max({a, b, h}) * 0.04;
        s.slab({{-a / 2, -h / 2}, {a / 2, -h / 2}, {b / 2, h / 2}, {-b / 2, h / 2}}, t, main);
        s.label(v3(0, t, -h / 2 - a * 0.08), label("a", a));
        s.label(v3(0, t, h / 2 + a * 0.08), label("b", b));
        measure(s, v3(-b / 2, t, h / 2), v3(-b / 2, t, -h / 2), label("h", h));
    } else if (id == QLatin1String("parallelogram")) {
        const double a = number(v, "a", 5), b = number(v, "b", 3), th = number(v, "th", 60) * pi / 180;
        const double dx = b * std::cos(th), dz = b * std::sin(th);
        const double ox = (a + dx) / 2, oz = dz / 2;
        const double t = std::max(a, b) * 0.04;
        s.slab({{-ox, -oz}, {a - ox, -oz}, {a + dx - ox, dz - oz}, {dx - ox, dz - oz}}, t, main);
        s.label(v3(a / 2 - ox, t, -oz - a * 0.08), label("a", a));
        s.label(v3(dx / 2 - ox - a * 0.1, t, dz / 2 - oz), label("b", b));
        s.label(v3(-ox + a * 0.14, t, -oz + a * 0.05), QStringLiteral("θ"));
    } else if (id == QLatin1String("rhombus")) {
        const double p = number(v, "p", 6), q = number(v, "q", 4);
        const double t = std::max(p, q) * 0.04;
        s.slab({{-p / 2, 0}, {0, -q / 2}, {p / 2, 0}, {0, q / 2}}, t, main);
        s.line(v3(-p / 2, t * 1.05, 0), v3(p / 2, t * 1.05, 0), QString(), true);
        s.line(v3(0, t * 1.05, -q / 2), v3(0, t * 1.05, q / 2), QString(), true);
        s.label(v3(p / 4, t, 0), label("p", p));
        s.label(v3(0, t, q / 4), label("q", q));
    } else if (id == QLatin1String("polygon")) {
        const int n = std::clamp(int(std::lround(number(v, "n", 6))), 3, 64);
        const double a = number(v, "a", 2);
        const double r = a / (2 * std::sin(pi / n));
        const double t = r * 0.08;
        std::vector<std::pair<double, double>> outline;
        for (int i = 0; i < n; ++i) {
            const double angle = 2 * pi * i / n - pi / 2 - pi / n;
            outline.push_back({r * std::cos(angle), r * std::sin(angle)});
        }
        s.slab(outline, t, main);
        s.line(v3(0, t * 1.05, 0), v3(outline[0].first, t * 1.05, outline[0].second), QString(), true);
        s.label(v3(0, t, -r * 1.12), label("a", a));
        s.label(v3(outline[0].first / 2, t, outline[0].second / 2), QStringLiteral("R"));
    } else if (id == QLatin1String("cube") || id == QLatin1String("cuboid")) {
        const double a = number(v, "a", 2);
        const double b = id == QLatin1String("cube") ? a : number(v, "b", 2);
        const double c = id == QLatin1String("cube") ? a : number(v, "c", 3);
        s.box(0, c / 2, 0, a, c, b, main);
        s.line(v3(-a / 2, 0, -b / 2), v3(a / 2, c, b / 2), QString(), true);
        s.label(v3(0, -0.08 * a, b / 2), label("a", a));
        if (id == QLatin1String("cuboid")) {
            s.label(v3(a / 2, -0.08 * a, 0), label("b", b));
            s.label(v3(a / 2, c / 2, b / 2), label("c", c));
        }
    } else if (id == QLatin1String("sphere")) {
        const double r = number(v, "r", 2);
        s.sphere(0, 0, 0, r, main);
        s.label(v3(0, r * 1.25, 0), label("r", r));
    } else if (id == QLatin1String("hemisphere")) {
        const double r = number(v, "r", 2);
        QVariantList vertices, faces;
        const int rings = 6, segments = 24;
        for (int i = 0; i <= rings; ++i) {
            const double lat = (pi / 2) * i / rings;
            for (int j = 0; j < segments; ++j) {
                const double lon = 2 * pi * j / segments;
                vertices << QVariant(v3(r * std::cos(lat) * std::cos(lon), r * std::sin(lat),
                                        r * std::cos(lat) * std::sin(lon)));
            }
        }
        for (int i = 0; i < rings; ++i) {
            for (int j = 0; j < segments; ++j) {
                const int k = (j + 1) % segments;
                faces << QVariant(QVariantList{i * segments + j, i * segments + k,
                                               (i + 1) * segments + k, (i + 1) * segments + j});
            }
        }
        QVariantList base;
        for (int j = 0; j < segments; ++j)
            base << j;
        faces << QVariant(base);
        s.mesh(vertices, faces, main);
        s.line(v3(0, 0, 0), v3(r, 0, 0), QString(), false, 2);
        s.label(v3(r / 2, -r * 0.12, 0), label("r", r));
    } else if (id == QLatin1String("cylinder") || id == QLatin1String("cone") || id == QLatin1String("frustum")) {
        const double h = number(v, "h", 3);
        const double bottom = id == QLatin1String("frustum") ? number(v, "rb", 3) : number(v, "r", 2);
        const double top = id == QLatin1String("cylinder") ? bottom
            : (id == QLatin1String("cone") ? 0 : number(v, "rt", 1.5));
        QVariantMap item{{"type", "cylinder"}, {"from", v3(0, 0, 0)}, {"to", v3(0, h, 0)},
                         {"radius", bottom}, {"radius2", top}, {"color", main}, {"segments", 40}};
        s.items.push_back(item);
        s.line(v3(0, 0, 0), v3(bottom, 0, 0), QString(), false, 2);
        s.label(v3(bottom / 2, -h * 0.06, 0), label(id == QLatin1String("frustum") ? "R" : "r", bottom));
        measure(s, v3(0, 0, 0), v3(0, h, 0), label("h", h));
        if (id == QLatin1String("frustum"))
            s.label(v3(top / 2, h * 1.06, 0), label("r", top));
    } else if (id == QLatin1String("pyramid")) {
        const double a = number(v, "a", 4), h = number(v, "h", 3);
        s.mesh({v3(-a / 2, 0, -a / 2), v3(a / 2, 0, -a / 2), v3(a / 2, 0, a / 2), v3(-a / 2, 0, a / 2), v3(0, h, 0)},
               {QVariantList{0, 1, 2, 3}, QVariantList{0, 1, 4}, QVariantList{1, 2, 4},
                QVariantList{2, 3, 4}, QVariantList{3, 0, 4}}, main);
        measure(s, v3(0, 0, 0), v3(0, h, 0), label("h", h));
        s.label(v3(0, -a * 0.06, a / 2), label("a", a));
    } else if (id == QLatin1String("tetrahedron")) {
        const double a = number(v, "a", 3);
        const double r = a / std::sqrt(3.0), h = a * std::sqrt(2.0 / 3);
        QVariantList vertices;
        for (int i = 0; i < 3; ++i) {
            const double angle = 2 * pi * i / 3;
            vertices << QVariant(v3(r * std::cos(angle), 0, r * std::sin(angle)));
        }
        vertices << QVariant(v3(0, h, 0));
        s.mesh(vertices, {QVariantList{0, 1, 2}, QVariantList{0, 1, 3}, QVariantList{1, 2, 3},
                          QVariantList{2, 0, 3}}, main);
        s.label(v3(0, h * 1.12, 0), label("a", a));
    } else if (id == QLatin1String("prism")) {
        const double a = number(v, "a", 2), L = number(v, "L", 5);
        s.extrude({{-a / 2, 0}, {a / 2, 0}, {0, a * std::sqrt(3.0) / 2}}, L, main);
        s.label(v3(0, -a * 0.1, L / 2), label("a", a));
        s.label(v3(a / 2 + a * 0.1, 0, 0), label("L", L));
    } else if (id == QLatin1String("torus")) {
        const double R = number(v, "rmaj", 3), r = number(v, "rmin", 1);
        s.items.push_back(QVariantMap{{"type", "torus"}, {"center", v3(0, 0, 0)}, {"radius", R},
                                      {"tube", r}, {"color", main}});
        s.line(v3(0, 0, 0), v3(R, 0, 0), QString(), true);
        s.label(v3(R / 2, r * 0.3, 0), label("R", R));
        s.label(v3(R, r * 1.4, 0), label("r", r));
    } else if (id == QLatin1String("pythagorean")) {
        const double a = number(v, "a", 3), b = number(v, "b", 4);
        const double c = std::hypot(a, b);
        const double t = c * 0.03;
        // The right angle at the origin, leg b along x and leg a along z,
        // with the square on each side that the theorem adds up.
        s.slab({{0, 0}, {b, 0}, {0, a}}, t * 2, main);
        s.slab({{0, 0}, {b, 0}, {b, -b}, {0, -b}}, t, purple);
        s.slab({{0, 0}, {0, a}, {-a, a}, {-a, 0}}, t, green);
        // The square on the hypotenuse, turned outward from it.
        const double nx = a / c, nz = b / c;
        s.slab({{b, 0}, {0, a}, {nx * c, a + nz * c}, {b + nx * c, nz * c}}, t, amber);
        s.label(v3(b / 2, t, -b / 2), QStringLiteral("b² = %1").arg(shortNumber(b * b)));
        s.label(v3(-a / 2, t, a / 2), QStringLiteral("a² = %1").arg(shortNumber(a * a)));
        s.label(v3(b / 2 + nx * c / 2, t, a / 2 + nz * c / 2), QStringLiteral("c² = %1").arg(shortNumber(c * c)));
    } else if (id == QLatin1String("distance")) {
        const double ax = number(v, "ax", 1), ay = number(v, "ay", 2), az = number(v, "az", 0);
        const double bx = number(v, "bx", 4), by = number(v, "by", 6), bz = number(v, "bz", 3);
        // Maths has z up; the view has y up, so the y and z axes swap.
        const double span = std::max({std::fabs(ax), std::fabs(ay), std::fabs(az), std::fabs(bx),
                                      std::fabs(by), std::fabs(bz), 1.0}) * 1.2;
        s.arrow(v3(0, 0, 0), v3(span, 0, 0), red, span * 0.008);
        s.arrow(v3(0, 0, 0), v3(0, 0, -span), green, span * 0.008);
        s.arrow(v3(0, 0, 0), v3(0, span, 0), blue, span * 0.008);
        s.label(v3(span * 1.05, 0, 0), QStringLiteral("x"), red);
        s.label(v3(0, 0, -span * 1.05), QStringLiteral("y"), green);
        s.label(v3(0, span * 1.05, 0), QStringLiteral("z"), blue);
        s.grid(0, span * 2, 10);
        const auto at = [](double x, double y, double z) { return v3(x, z, -y); };
        const double r = span * 0.05;
        s.sphere(ax, az, -ay, r, main);
        s.sphere(bx, bz, -by, r, amber);
        s.cylinder(at(ax, ay, az), at(bx, by, bz), r * 0.3, grey);
        s.line(at(ax, ay, az), at(ax, ay, 0), QString(), true, 1);
        s.line(at(bx, by, bz), at(bx, by, 0), QString(), true, 1);
        s.sphere((ax + bx) / 2, (az + bz) / 2, -(ay + by) / 2, r * 0.6, green);
        s.label(at(ax, ay, az + span * 0.08), QStringLiteral("A"));
        s.label(at(bx, by, bz + span * 0.08), QStringLiteral("B"));
        s.label(at((ax + bx) / 2, (ay + by) / 2, (az + bz) / 2 + span * 0.07),
                QStringLiteral("d = %1").arg(shortNumber(std::sqrt((bx - ax) * (bx - ax) + (by - ay) * (by - ay)
                                                                   + (bz - az) * (bz - az)))));
    }
}

// A small car: a body, a cabin and four wheels, its front toward +x.
void car(Scene &s, double x, const QString &color) {
    s.box(x, 0.45, 0, 1.6, 0.4, 0.8, color);
    s.box(x - 0.1, 0.8, 0, 0.8, 0.32, 0.7, color);
    for (int i = 0; i < 4; ++i) {
        const double wx = x + (i & 1 ? 0.5 : -0.5), wz = i & 2 ? 0.42 : -0.42;
        s.cylinder(v3(wx, 0.22, wz - 0.06), v3(wx, 0.22, wz + 0.06), 0.22, "#3b4048");
    }
}

using Point = std::array<double, 3>;

// A coil: turns of wire around an axis through the centre. axis 0 is x,
// 1 is y.
std::vector<Point> helix(const Point &centre, int axis, double radius, double length, double turns) {
    std::vector<Point> points;
    const int steps = std::max(8, int(turns * 14));
    for (int i = 0; i <= steps; ++i) {
        const double t = double(i) / steps;
        const double a = 2 * pi * turns * t;
        const double along = -length / 2 + length * t;
        if (axis == 0)
            points.push_back({centre[0] + along, centre[1] + radius * std::cos(a), centre[2] + radius * std::sin(a)});
        else
            points.push_back({centre[0] + radius * std::cos(a), centre[1] + along, centre[2] + radius * std::sin(a)});
    }
    return points;
}

std::vector<Point> ring(const Point &centre, double radius, int axis = 1, int steps = 40) {
    std::vector<Point> points;
    for (int i = 0; i < steps; ++i) {
        const double a = 2 * pi * i / steps;
        if (axis == 1)
            points.push_back({centre[0] + radius * std::cos(a), centre[1], centre[2] + radius * std::sin(a)});
        else
            points.push_back({centre[0], centre[1] + radius * std::cos(a), centre[2] + radius * std::sin(a)});
    }
    return points;
}

const char *const copper = "#c88033";
const char *const wire = "#b9bec6";
const char *const field = "#c792ea";

// The colours of the resistor colour code (IEC 60062), as painted on real
// resistors.
QString bandColor(const QString &name) {
    static const QHash<QString, QString> colors = {
        {"black", "#1c1c1c"}, {"brown", "#7a4a26"}, {"red", "#d0312d"}, {"orange", "#f07c1d"},
        {"yellow", "#f2d02b"}, {"green", "#2e9e4f"}, {"blue", "#2f6fd6"}, {"violet", "#8a4fc7"},
        {"grey", "#8f8f8f"}, {"white", "#f2f2f2"}, {"gold", "#cfa93a"}, {"silver", "#c4c8cc"},
    };
    return colors.value(name, QStringLiteral("#1c1c1c"));
}

// A through-hole resistor lying along x: wire leads, a beige body with
// wider ends, and its value in four colour bands.
void resistor(Scene &s, double x, double y, double ohms) {
    // A little larger than life next to the battery, so the bands read.
    const double k = 1.25;
    const QString lead = QStringLiteral("#c7ccd1"), body = QStringLiteral("#e3cfa6");
    s.cylinder(v3(x - 0.55 * k, y, 0), v3(x - 0.4 * k, y, 0), 0.022 * k, lead);
    s.cylinder(v3(x + 0.4 * k, y, 0), v3(x + 0.55 * k, y, 0), 0.022 * k, lead);
    s.cylinder(v3(x - 0.4 * k, y, 0), v3(x - 0.27 * k, y, 0), 0.15 * k, body);
    s.cylinder(v3(x - 0.27 * k, y, 0), v3(x + 0.27 * k, y, 0), 0.125 * k, body);
    s.cylinder(v3(x + 0.27 * k, y, 0), v3(x + 0.4 * k, y, 0), 0.15 * k, body);
    // Two digits and the multiplier together at one end, the tolerance
    // apart at the other, which is how the code is read the right way round.
    const QStringList bands = Sciences::resistorBands(ohms);
    const double at[4] = {-0.33 * k, -0.18 * k, -0.06 * k, 0.33 * k};
    for (int i = 0; i < 4; ++i) {
        const double width = (i == 0 || i == 3 ? 0.045 : 0.04) * k;
        const double radius = (i == 0 || i == 3 ? 0.153 : 0.128) * k;
        s.cylinder(v3(x + at[i] - width / 2, y, 0), v3(x + at[i] + width / 2, y, 0), radius, bandColor(bands[i]));
    }
}

void battery(Scene &s, double x, double y) {
    s.cylinder(v3(x, y - 0.5, 0), v3(x, y + 0.4, 0), 0.24, "#3b4048");
    s.cylinder(v3(x, y + 0.4, 0), v3(x, y + 0.55, 0), 0.24, red);
    s.cylinder(v3(x, y + 0.55, 0), v3(x, y + 0.65, 0), 0.08, grey);
    s.label(v3(x - 0.45, y + 0.45, 0), QStringLiteral("+"), red);
    s.label(v3(x - 0.45, y - 0.45, 0), QStringLiteral("−"), blue);
}

// The rectangle of wire every circuit hangs on, with electrons running
// round it.
void loop(Scene &s, double phase, double w = 4, double h = 2.4, int electrons = 14) {
    const std::vector<Point> corners = {{-w / 2, -h / 2, 0}, {w / 2, -h / 2, 0}, {w / 2, h / 2, 0}, {-w / 2, h / 2, 0}};
    s.tube(corners, 0.035, wire, true);
    for (int i = 0; i < 4; ++i)
        s.sphere(corners[i][0], corners[i][1], 0, 0.05, wire, 1, 4);
    const double perimeter = 2 * (w + h);
    for (int i = 0; i < electrons; ++i) {
        // Electrons drift against the current: round the loop the other way.
        double d = std::fmod((double(i) / electrons - phase * 0.25 + 2) * perimeter, perimeter);
        double x, y;
        if (d < w) { x = -w / 2 + d; y = -h / 2; }
        else if ((d -= w) < h) { x = w / 2; y = -h / 2 + d; }
        else if ((d -= h) < w) { x = w / 2 - d; y = h / 2; }
        else { d -= w; x = -w / 2; y = h / 2 - d; }
        s.dot(x, y, 0.07, 0.06, "#7fb6ff");
    }
}

void magnetPoles(Scene &s, double gap) {
    s.box(-gap / 2 - 0.5, 0, 0, 1, 1.6, 1.8, red);
    s.box(gap / 2 + 0.5, 0, 0, 1, 1.6, 1.8, blue);
    s.label(v3(-gap / 2 - 0.5, 1.05, 0), QStringLiteral("N"), red);
    s.label(v3(gap / 2 + 0.5, 1.05, 0), QStringLiteral("S"), blue);
    for (int i = -1; i <= 1; ++i)
        s.arrow(v3(-gap / 2 + 0.05, 0.55 * i, -0.75), v3(gap / 2 - 0.05, 0.55 * i, -0.75), field, 0.015);
}

bool electricScene(Scene &s, const QString &id, const QVariantMap &v, double phase) {
    const QString main = s.accent();
    if (id == QLatin1String("ohm") || id == QLatin1String("power") || id == QLatin1String("charge")
        || id == QLatin1String("joule") || id == QLatin1String("series") || id == QLatin1String("parallel")
        || id == QLatin1String("rc")) {
        loop(s, phase);
        battery(s, -2, 0);
        s.label(v3(-2.55, 0, 0), id == QLatin1String("charge") ? QStringLiteral("I") : QStringLiteral("V"));
        if (id == QLatin1String("series")) {
            const char *ids[] = {"ra", "rb", "rc"};
            const double fallback[] = {10, 20, 30};
            for (int i = 0; i < 3; ++i) {
                const double ohms = number(v, ids[i], fallback[i]);
                resistor(s, -1.25 + 1.25 * i, 1.2, ohms);
                s.label(v3(-1.25 + 1.25 * i, 1.65 + (i % 2) * 0.3, 0),
                        QStringLiteral("R%1 = %2 Ω").arg(QChar(0x2081 + i)).arg(shortNumber(ohms)));
            }
        } else if (id == QLatin1String("parallel")) {
            s.tube({{-1, 1.2, 0}, {-1, 0.2, 0}, {1, 0.2, 0}, {1, 1.2, 0}}, 0.035, wire);
            const double ra = number(v, "ra", 10), rb = number(v, "rb", 20);
            resistor(s, 0, 1.2, ra);
            resistor(s, 0, 0.2, rb);
            s.label(v3(0, 1.6, 0), QStringLiteral("R₁ = %1 Ω").arg(shortNumber(ra)));
            s.label(v3(0, -0.2, 0), QStringLiteral("R₂ = %1 Ω").arg(shortNumber(rb)));
        } else if (id == QLatin1String("power")) {
            s.cylinder(v3(0, 1.2, 0), v3(0, 1.45, 0), 0.16, grey);
            s.sphere(0, 1.75, 0, 0.35, "#fff3b0", 0.9);
            s.sphere(0, 1.75, 0, 0.55 + 0.05 * std::sin(phase * 2 * pi * 4), "#fff3b0", 0.2);
            s.label(v3(0, 2.5, 0), QStringLiteral("P"));
        } else {
            // Electric charge has no resistance of its own: a 100 Ω one.
            const bool known = id != QLatin1String("charge");
            const double ohms = known ? number(v, "R", 6) : 100;
            resistor(s, 0, 1.2, ohms);
            s.label(v3(0, 1.6, 0), known ? QStringLiteral("R = %1 Ω").arg(shortNumber(ohms)) : QStringLiteral("R"));
            if (id == QLatin1String("joule")) {
                s.box(0, 1.2, 0, 0.9, 0.35, 0.35, "#ff6a3d", 0, 0.25 + 0.15 * std::sin(phase * 2 * pi * 2));
                for (int i = -1; i <= 1; ++i) {
                    std::vector<Point> heat;
                    for (int k = 0; k < 8; ++k)
                        heat.push_back({0.25 * i + 0.06 * std::sin(k + phase * 2 * pi), 1.45 + 0.12 * k, 0});
                    s.polyline(heat, "#ff8a5c");
                }
            }
            if (id == QLatin1String("rc")) {
                s.box(2, 0.12, 0, 0.6, 0.05, 0.6, grey);
                s.box(2, -0.12, 0, 0.6, 0.05, 0.6, grey);
                s.label(v3(2.55, 0, 0), QStringLiteral("C"));
            }
        }
        s.arrow(v3(-0.6, -1.5, 0), v3(0.6, -1.5, 0), green, 0.03);
        s.label(v3(0, -1.8, 0), QStringLiteral("I"), green);
        return true;
    }
    if (id == QLatin1String("resistivity")) {
        s.cylinder(v3(-2.5, 0, 0), v3(2.5, 0, 0), 0.4, copper, 0.45);
        for (int i = 0; i < 16; ++i) {
            const double x = -2.4 + std::fmod(phase * 4.8 + i * 0.3, 4.8);
            s.dot(x, 0.2 * std::sin(i * 2.1), 0.2 * std::cos(i * 2.1), 0.05, "#7fb6ff");
        }
        s.cylinder(v3(2.5, 0, 0), v3(2.52, 0, 0), 0.4, copper);
        measure(s, v3(-2.5, -0.7, 0), v3(2.5, -0.7, 0), QStringLiteral("L"));
        s.label(v3(2.9, 0.5, 0), QStringLiteral("A"));
        return true;
    }
    if (id == QLatin1String("coulomb")) {
        const double qa = number(v, "qa", 1), qb = number(v, "qb", -1);
        const auto colour = [](double q) { return QString::fromLatin1(q >= 0 ? red : blue); };
        s.sphere(-1.6, 0, 0, 0.45, colour(qa));
        s.sphere(1.6, 0, 0, 0.45, colour(qb));
        s.label(v3(-1.6, 0.75, 0), qa >= 0 ? QStringLiteral("q₁ +") : QStringLiteral("q₁ −"));
        s.label(v3(1.6, 0.75, 0), qb >= 0 ? QStringLiteral("q₂ +") : QStringLiteral("q₂ −"));
        // Like charges push apart, unlike ones pull together.
        const bool repel = qa * qb > 0;
        s.arrow(v3(-1.6 + (repel ? -0.5 : 0.5), 0, 0), v3(-1.6 + (repel ? -1.5 : 1.3), 0, 0), amber);
        s.arrow(v3(1.6 + (repel ? 0.5 : -0.5), 0, 0), v3(1.6 + (repel ? 1.5 : -1.3), 0, 0), amber);
        s.label(v3(0, 0.35, 0), QStringLiteral("F"), amber);
        s.line(v3(-1.6, -0.9, 0), v3(1.6, -0.9, 0), QString(), true);
        s.label(v3(0, -1.15, 0), QStringLiteral("r"));
        return true;
    }
    if (id == QLatin1String("efield")) {
        s.sphere(0, 0, 0, 0.35, red);
        s.label(v3(0, 0.6, 0), QStringLiteral("+q"), red);
        const int n = 18;
        for (int i = 0; i < n; ++i) {
            // Directions spread evenly over a sphere.
            const double y = 1 - 2 * (i + 0.5) / n, r = std::sqrt(1 - y * y), a = i * 2.39996;
            const double x = r * std::cos(a), z = r * std::sin(a);
            const double grow = 1.5 + 0.25 * std::sin(2 * pi * phase);
            s.arrow(v3(x * 0.5, y * 0.5, z * 0.5), v3(x * grow, y * grow, z * grow), field, 0.02);
        }
        s.sphere(2.4, 0, 0, 0.08, main);
        s.line(v3(0, 0, 0), v3(2.4, 0, 0), QString(), true);
        s.label(v3(1.6, -0.3, 0), QStringLiteral("r"));
        s.label(v3(2.4, 0.35, 0), QStringLiteral("E"), main);
        return true;
    }
    if (id == QLatin1String("capacitance") || id == QLatin1String("capenergy")) {
        s.box(0, 0.6, 0, 2.4, 0.08, 2.4, red);
        s.box(0, -0.6, 0, 2.4, 0.08, 2.4, blue);
        s.label(v3(1.5, 0.75, 1.2), QStringLiteral("+"), red);
        s.label(v3(1.5, -0.75, 1.2), QStringLiteral("−"), blue);
        for (int i = -1; i <= 1; ++i) {
            for (int k = -1; k <= 1; ++k)
                s.arrow(v3(i * 0.7, 0.52, k * 0.7), v3(i * 0.7, -0.52, k * 0.7), field, 0.02);
        }
        measure(s, v3(-1.45, 0.6, 1.2), v3(-1.45, -0.6, 1.2), QStringLiteral("d"));
        s.label(v3(0, 0.95, -1.2), QStringLiteral("A"));
        s.cylinder(v3(0, 0.64, 0), v3(0, 1.5, 0), 0.03, wire);
        s.cylinder(v3(0, -0.64, 0), v3(0, -1.5, 0), 0.03, wire);
        return true;
    }
    if (id == QLatin1String("lorentz") || id == QLatin1String("cyclotron")) {
        for (int i = -1; i <= 1; ++i) {
            for (int k = -1; k <= 1; ++k)
                s.arrow(v3(i * 1.4, -1, k * 1.4), v3(i * 1.4, 1, k * 1.4), field, 0.015);
        }
        s.label(v3(-1.4, 1.3, -1.4), QStringLiteral("B"), field);
        s.polyline(ring({0, 0, 0}, 1.6, 1, 48), grey, true, true);
        const double a = 2 * pi * phase;
        const double x = 1.6 * std::cos(a), z = 1.6 * std::sin(a);
        s.sphere(x, 0, z, 0.16, main);
        const double tx = -std::sin(a), tz = std::cos(a);
        s.arrow(v3(x, 0, z), v3(x + tx, 0, z + tz), green);
        s.label(v3(x + tx * 1.2, 0.25, z + tz * 1.2), QStringLiteral("v"), green);
        s.arrow(v3(x, 0, z), v3(x * 0.45, 0, z * 0.45), red);
        s.label(v3(x * 0.4, 0.3, z * 0.4), QStringLiteral("F"), red);
        return true;
    }
    if (id == QLatin1String("wireforce")) {
        magnetPoles(s, 2.4);
        s.cylinder(v3(0, 0, -2), v3(0, 0, 2), 0.07, copper);
        s.arrow(v3(0, 0.3, -1.6), v3(0, 0.3, -0.6), green, 0.03);
        s.label(v3(0, 0.55, -1.1), QStringLiteral("I"), green);
        const double lift = 0.15 * std::sin(2 * pi * phase);
        s.arrow(v3(0, 0.1, 0.8), v3(0, 1.4 + lift, 0.8), amber);
        s.label(v3(0.3, 1.5 + lift, 0.8), QStringLiteral("F"), amber);
        return true;
    }
    if (id == QLatin1String("longwire")) {
        s.cylinder(v3(0, -2, 0), v3(0, 2, 0), 0.07, copper);
        s.arrow(v3(0.3, 1.2, 0), v3(0.3, 2, 0), green, 0.03);
        s.label(v3(0.55, 1.7, 0), QStringLiteral("I"), green);
        for (int level = -1; level <= 1; ++level) {
            for (double r : {0.6, 1.2}) {
                s.polyline(ring({0, level * 1.0, 0}, r), field, true);
                // The field turns anticlockwise seen from above: right hand,
                // thumb along the current.
                const double a = 2 * pi * phase + level + r;
                s.arrow(v3(r * std::cos(a), level, r * std::sin(a)),
                        v3(r * std::cos(a) + 0.3 * std::sin(a), level, r * std::sin(a) - 0.3 * std::cos(a)),
                        field, 0.02);
            }
        }
        s.line(v3(0, 0, 0), v3(1.2, 0, 0), QString(), true);
        s.label(v3(0.9, 0.2, 0), QStringLiteral("r"));
        s.label(v3(-1.4, 1.2, 0), QStringLiteral("B"), field);
        return true;
    }
    if (id == QLatin1String("solenoid") || id == QLatin1String("inductance") || id == QLatin1String("indenergy")) {
        const double turns = std::clamp(number(v, "N", 200) / 25, 6.0, 18.0);
        s.tube(helix({0, 0, 0}, 0, 0.8, 4, turns), 0.05, copper);
        if (id != QLatin1String("solenoid"))
            s.cylinder(v3(-2.2, 0, 0), v3(2.2, 0, 0), 0.55, grey, 0.5);
        const double pulse = 0.25 * std::sin(2 * pi * phase);
        for (int i = -1; i <= 1; ++i)
            s.arrow(v3(-1.6, i * 0.3, 0), v3(1.6 + pulse, i * 0.3, 0), field, 0.02);
        s.label(v3(2.3 + pulse, 0.3, 0), QStringLiteral("B"), field);
        measure(s, v3(-2, -1.2, 0), v3(2, -1.2, 0), id == QLatin1String("solenoid") ? QStringLiteral("L") : QStringLiteral("l"));
        s.label(v3(0, 1.2, 0), QStringLiteral("N"));
        return true;
    }
    if (id == QLatin1String("flux")) {
        const double th = number(v, "th", 30) * pi / 180;
        for (int i = -1; i <= 1; ++i) {
            for (int k = -1; k <= 1; ++k)
                s.arrow(v3(i * 0.8, -1.4, k * 0.8), v3(i * 0.8, 1.4, k * 0.8), field, 0.015);
        }
        // A square loop tilted by θ about the x axis; its normal starts up.
        const double c = std::cos(th), sn = std::sin(th);
        std::vector<Point> square;
        for (const auto &corner : std::vector<std::pair<double, double>>{{-1.2, -1.2}, {1.2, -1.2}, {1.2, 1.2}, {-1.2, 1.2}})
            square.push_back({corner.first, -corner.second * sn, corner.second * c});
        s.tube(square, 0.05, copper, true);
        s.arrow(v3(0, 0, 0), v3(0, 1.6 * c, 1.6 * sn), green);
        s.label(v3(0, 1.8 * c + 0.1, 1.8 * sn), QStringLiteral("n"), green);
        s.label(v3(0.3, 0.6, 0.15), QStringLiteral("θ"));
        s.label(v3(1.2, 1.6, 0), QStringLiteral("B"), field);
        return true;
    }
    if (id == QLatin1String("faraday")) {
        s.tube(helix({0, 0, 0}, 0, 0.8, 2, 8), 0.05, copper);
        // The magnet moves in and out of the coil.
        const double x = 2.3 + 0.9 * std::cos(2 * pi * phase);
        s.box(x - 0.6, 0, 0, 1.2, 0.5, 0.5, red);
        s.box(x + 0.6, 0, 0, 1.2, 0.5, 0.5, blue);
        s.label(v3(x - 0.6, 0.45, 0), QStringLiteral("N"), red);
        s.label(v3(x + 0.6, 0.45, 0), QStringLiteral("S"), blue);
        // A lamp on the coil glows while the magnet moves.
        const double speed = std::fabs(std::sin(2 * pi * phase));
        s.tube({{-1, 0.8, 0}, {-1, 1.8, 0}, {-0.25, 1.8, 0}}, 0.03, wire);
        s.tube({{1, 0.8, 0}, {1, 1.8, 0}, {0.25, 1.8, 0}}, 0.03, wire);
        s.sphere(0, 1.85, 0, 0.25, "#fff3b0", 0.3 + 0.7 * speed);
        s.label(v3(0, 2.4, 0), QStringLiteral("ε"));
        return true;
    }
    if (id == QLatin1String("motional")) {
        s.box(0, 0, -0.8, 5.2, 0.08, 0.1, wire);
        s.box(0, 0, 0.8, 5.2, 0.08, 0.1, wire);
        s.box(-2.6, 0, 0, 0.1, 0.08, 1.7, wire);
        s.box(-2.6, 0.05, 0, 0.26, 0.26, 0.8, "#d9b38c");
        const double x = -1.8 + 3.8 * phase;
        s.cylinder(v3(x, 0.08, -1), v3(x, 0.08, 1), 0.07, copper);
        s.arrow(v3(x, 0.4, 0), v3(x + 1, 0.4, 0), green);
        s.label(v3(x + 0.5, 0.7, 0), QStringLiteral("v"), green);
        for (int i = -2; i <= 2; ++i)
            s.arrow(v3(i * 1.1, -0.6, -0.4), v3(i * 1.1, 0.6, -0.4), field, 0.015);
        s.label(v3(-2.2, 0.85, -0.4), QStringLiteral("B"), field);
        s.label(v3(x + 0.2, 0.2, 1.2), QStringLiteral("L"));
        return true;
    }
    if (id == QLatin1String("generator")) {
        magnetPoles(s, 3);
        const double a = 2 * pi * phase;
        const double c = std::cos(a), sn = std::sin(a);
        s.tube({{-c, -sn, -1.2}, {c, sn, -1.2}, {c, sn, 1.2}, {-c, -sn, 1.2}}, 0.05, copper, true);
        s.cylinder(v3(0, 0, -2), v3(0, 0, 2), 0.05, grey);
        s.cylinder(v3(0, 0, 1.6), v3(0, 0, 1.8), 0.18, copper);
        s.label(v3(0.4, 0.4, 2), QStringLiteral("ω"));
        s.label(v3(0, 1.4, 0), QStringLiteral("ε = %1·ε₀").arg(Sciences::formatScience(std::round(sn * 100) / 100)));
        return true;
    }
    if (id == QLatin1String("transformer")) {
        s.box(-1.1, 0, 0, 0.4, 2.6, 0.4, grey);
        s.box(1.1, 0, 0, 0.4, 2.6, 0.4, grey);
        s.box(0, 1.5, 0, 2.6, 0.4, 0.4, grey);
        s.box(0, -1.5, 0, 2.6, 0.4, 0.4, grey);
        const double np = std::max(1e-9, number(v, "np", 1150)), ns = std::max(1e-9, number(v, "ns", 60));
        const double primary = 12, secondary = std::clamp(12 * ns / np, 2.0, 30.0);
        s.tube(helix({-1.1, 0, 0}, 1, 0.38, 2, primary), 0.04, copper);
        s.tube(helix({1.1, 0, 0}, 1, 0.38, 2, secondary), 0.04, copper);
        s.label(v3(-1.9, 0, 0), QStringLiteral("N₁, V₁"));
        s.label(v3(1.9, 0, 0), QStringLiteral("N₂, V₂"));
        return true;
    }
    return false;
}

// A deterministic scatter in [0, 1), so particles sit still between frames.
double scatter(int i, double salt) {
    const double x = std::sin(i * 12.9898 + salt * 78.233) * 43758.5453;
    return x - std::floor(x);
}

void flame(Scene &s, double x, double y, double z, double phase) {
    const double flicker = 0.08 * std::sin(2 * pi * phase * 5);
    s.cylinder(v3(x, y, z), v3(x, y + 0.7 + flicker, z), 0.25, "#ff7a1a", 0.85, 0);
    s.cylinder(v3(x, y, z), v3(x, y + 0.45 - flicker, z), 0.14, "#ffd23f", 0.95, 0);
}

bool thermalScene(Scene &s, const QString &id, const QVariantMap &v, double phase) {
    const QString main = s.accent();
    if (id == QLatin1String("idealgas")) {
        // A gas in a cylinder under a piston; the hotter, the faster.
        const double T = std::clamp(number(v, "T", 273), 1.0, 5000.0);
        const double height = 2.2;
        s.cylinder(v3(0, 0, 0), v3(0, 3, 0), 1.1, grey, 0.22);
        s.cylinder(v3(0, height, 0), v3(0, height + 0.15, 0), 1.08, main);
        s.cylinder(v3(0, height + 0.15, 0), v3(0, 3.6, 0), 0.08, grey);
        const double speed = std::sqrt(T / 273);
        for (int i = 0; i < 26; ++i) {
            const double a = 2 * pi * scatter(i, 1) + phase * 2 * pi * speed * (i % 2 ? 1 : -1);
            const double r = 0.85 * std::sqrt(scatter(i, 2));
            const double y = 0.1 + (height - 0.2) * std::fabs(std::sin(scatter(i, 3) * 6 + phase * 2 * pi * speed));
            s.dot(r * std::cos(a), y, r * std::sin(a), 0.07, i % 3 ? red : amber);
        }
        s.label(v3(0, 3.8, 0), QStringLiteral("P"));
        s.label(v3(1.5, 1.1, 0), QStringLiteral("V, T"));
        return true;
    }
    if (id == QLatin1String("heat") || id == QLatin1String("latent")) {
        // A pan on a flame: water warming, or an ice cube melting.
        s.cylinder(v3(0, 0.6, 0), v3(0, 1.8, 0), 1.0, grey, 0.35);
        s.cylinder(v3(0, 0.6, 0), v3(0, 0.62, 0), 1.0, grey);
        flame(s, -0.4, -0.3, 0, phase);
        flame(s, 0.4, -0.3, 0.1, phase + 0.3);
        flame(s, 0, -0.3, -0.3, phase + 0.6);
        if (id == QLatin1String("heat")) {
            const double warm = 0.5 + 0.5 * std::sin(2 * pi * phase);
            s.cylinder(v3(0, 0.62, 0), v3(0, 1.5, 0), 0.97,
                       warm > 0.5 ? QStringLiteral("#6f9fe0") : QStringLiteral("#4f8fd6"), 0.55);
            s.cylinder(v3(0.6, 0.8, 0), v3(0.6, 2.6, 0), 0.05, "#f2f2f2", 0.8);
            s.cylinder(v3(0.6, 0.8, 0), v3(0.6, 1.2 + 1.2 * warm, 0), 0.03, red);
            s.label(v3(0.95, 2.4, 0), QStringLiteral("ΔT"));
        } else {
            const double size = 0.9 * (1 - 0.7 * phase);
            s.cylinder(v3(0, 0.62, 0), v3(0, 0.62 + 0.3 * phase, 0), 0.97, water, 0.5);
            s.box(0, 0.62 + size / 2 + 0.3 * phase, 0, size, size, size, "#d8f0ff", 0, 0.85);
            s.label(v3(0, 2.1, 0), QStringLiteral("m · L"));
        }
        s.label(v3(-1.4, 1.2, 0), QStringLiteral("Q"));
        return true;
    }
    if (id == QLatin1String("expansion")) {
        const double grow = 1 + 0.08 * (0.5 + 0.5 * std::sin(2 * pi * phase));
        s.box(0, 0.6, 0, 4 * grow, 0.3, 0.3, "#c0c6cc");
        s.box(0, 0.6, 0, 4, 0.3, 0.3, "#ffffff", 0, 0.15);
        for (int i = -1; i <= 1; ++i)
            flame(s, i * 1.2, -0.3, 0, phase + i * 0.3);
        measure(s, v3(-2, 1.1, 0), v3(2, 1.1, 0), QStringLiteral("L₀"));
        s.label(v3(2 * grow + 0.3, 0.6, 0), QStringLiteral("ΔL"));
        return true;
    }
    if (id == QLatin1String("carnot")) {
        s.box(-2.4, 0, 0, 1.2, 1.6, 1.2, red);
        s.box(2.4, 0, 0, 1.2, 1.6, 1.2, blue);
        s.label(v3(-2.4, 1.1, 0), QStringLiteral("T_h"), red);
        s.label(v3(2.4, 1.1, 0), QStringLiteral("T_c"), blue);
        // The engine: a wheel turning.
        const double a = 2 * pi * phase;
        s.cylinder(v3(0, 0, -0.2), v3(0, 0, 0.2), 0.7, main);
        s.cylinder(v3(0, 0, 0.21), v3(0.6 * std::cos(a), 0.6 * std::sin(a), 0.21), 0.05, "#ffffff");
        s.arrow(v3(-1.7, 0, 0), v3(-0.8, 0, 0), red);
        s.label(v3(-1.25, 0.3, 0), QStringLiteral("Q_h"), red);
        s.arrow(v3(0.8, 0, 0), v3(1.7, 0, 0), blue);
        s.label(v3(1.25, 0.3, 0), QStringLiteral("Q_c"), blue);
        s.arrow(v3(0, -0.8, 0), v3(0, -1.8, 0), green);
        s.label(v3(0.3, -1.4, 0), QStringLiteral("W"), green);
        return true;
    }
    if (id == QLatin1String("radiation")) {
        const double T = std::clamp(number(v, "T", 300), 1.0, 30000.0);
        // Red when warm, white when very hot.
        const QString colour = T < 800 ? QStringLiteral("#7a3b2e") : T < 1500 ? QStringLiteral("#e0502a")
            : T < 3000 ? QStringLiteral("#ffb347") : QStringLiteral("#fff4d6");
        s.sphere(0, 0, 0, 0.9, colour);
        s.sphere(0, 0, 0, 1.1 + 0.05 * std::sin(2 * pi * phase), colour, 0.2);
        const int n = 14;
        for (int i = 0; i < n; ++i) {
            const double y = 1 - 2 * (i + 0.5) / n, r = std::sqrt(1 - y * y), a = i * 2.39996;
            const double out = 1.3 + 0.5 * phase;
            s.arrow(v3(r * std::cos(a) * 1.2, y * 1.2, r * std::sin(a) * 1.2),
                    v3(r * std::cos(a) * (out + 0.6), y * (out + 0.6), r * std::sin(a) * (out + 0.6)), amber, 0.02);
        }
        s.label(v3(0, 1.4, 0.9), QStringLiteral("T"));
        return true;
    }
    return false;
}

bool waveScene(Scene &s, const QString &id, const QVariantMap &v, double phase) {
    const QString main = s.accent();
    if (id == QLatin1String("wave")) {
        std::vector<Point> points;
        for (int i = 0; i <= 120; ++i) {
            const double x = -4 + 8.0 * i / 120;
            points.push_back({x, 0.8 * std::sin(2 * pi * (x / 2.5 - phase)), 0});
        }
        s.tube(points, 0.05, main);
        s.line(v3(-4, 0, 0), v3(4, 0, 0), QString(), true, 1);
        // One wavelength between two crests.
        const double crest = 2.5 * (0.25 + phase) - 2.5;
        measure(s, v3(crest, 1.1, 0), v3(crest + 2.5, 1.1, 0), QStringLiteral("λ"));
        s.arrow(v3(2.5, -1.3, 0), v3(3.7, -1.3, 0), green);
        s.label(v3(3.1, -1.0, 0), QStringLiteral("v"), green);
        return true;
    }
    if (id == QLatin1String("doppler")) {
        // Fronts sent from where the source was: crowded ahead, spread behind.
        const double speed = std::clamp(number(v, "vs", 30) / std::max(1.0, number(v, "c", 343)), -0.8, 0.8);
        const double x = -1.5 + 3 * phase * speed / std::max(0.1, std::fabs(speed)) * (speed != 0 ? 1 : 0);
        for (int k = 1; k <= 5; ++k) {
            const double age = k * 0.6;
            const double from = x - speed * age * 1.6;
            s.polyline(ring({from, 0, 0}, age * 1.6), main, true);
        }
        s.sphere(x, 0, 0, 0.18, amber);
        s.arrow(v3(x, 0.4, 0), v3(x + (speed >= 0 ? 0.8 : -0.8), 0.4, 0), green);
        s.label(v3(x, 0.75, 0), QStringLiteral("v_s"), green);
        s.cylinder(v3(5, -0.5, 0), v3(5, 0.3, 0), 0.12, grey);
        s.sphere(5, 0.45, 0, 0.16, grey);
        s.label(v3(5, 0.9, 0), QStringLiteral("f′"));
        return true;
    }
    if (id == QLatin1String("soundlevel")) {
        s.box(-2, 0, 0, 0.8, 1.4, 1.2, "#3b4048");
        s.cylinder(v3(-1.6, 0, 0), v3(-1.3, 0, 0), 0.5, grey, 1, 0.25);
        for (int k = 0; k < 4; ++k) {
            const double r = 0.6 + std::fmod(phase + k * 0.25, 1.0) * 3.4;
            std::vector<Point> arc;
            for (int i = -10; i <= 10; ++i) {
                const double a = i * 0.07;
                arc.push_back({-1.3 + r * std::cos(a), r * std::sin(a), 0});
            }
            s.polyline(arc, main);
        }
        s.label(v3(1.8, 1.2, 0), QStringLiteral("dB"));
        return true;
    }
    if (id == QLatin1String("string")) {
        const int n = std::clamp(int(std::lround(number(v, "n", 1))), 1, 8);
        s.box(-3, 0, 0, 0.2, 1.2, 0.6, grey);
        s.box(3, 0, 0, 0.2, 1.2, 0.6, grey);
        const double swing = 0.6 * std::cos(2 * pi * phase * 2);
        std::vector<Point> points;
        for (int i = 0; i <= 120; ++i) {
            const double x = -3 + 6.0 * i / 120;
            points.push_back({x, swing * std::sin(n * pi * (x + 3) / 6), 0});
        }
        s.tube(points, 0.035, main);
        measure(s, v3(-3, -1, 0), v3(3, -1, 0), QStringLiteral("L"));
        s.label(v3(0, 1, 0), QStringLiteral("n = %1").arg(n));
        return true;
    }
    if (id == QLatin1String("hooke") || id == QLatin1String("spring")) {
        // A mass bobbing on a spring hung from a beam.
        const double stretch = id == QLatin1String("spring") ? 0.5 * std::sin(2 * pi * phase) : 0.4 * phase;
        const double top = 2.5, length = 2 + stretch;
        s.box(0, top + 0.1, 0, 2, 0.2, 0.8, grey);
        std::vector<Point> coil = helix({0, top - length / 2, 0}, 1, 0.3, length, 10);
        s.tube(coil, 0.035, "#c7ccd1");
        s.box(0, top - length - 0.35, 0, 0.7, 0.7, 0.7, main);
        if (id == QLatin1String("hooke")) {
            s.arrow(v3(0.6, top - length - 0.35, 0), v3(0.6, top - length + 0.6, 0), red);
            s.label(v3(0.9, top - length + 0.2, 0), QStringLiteral("F"), red);
            measure(s, v3(-0.8, top - 2, 0), v3(-0.8, top - length, 0), QStringLiteral("x"));
        } else {
            s.label(v3(0.6, top - 1, 0), QStringLiteral("k"));
            s.label(v3(0.6, top - length - 0.35, 0.4), QStringLiteral("m"));
        }
        s.line(v3(-1, top - 2.35, 0), v3(1, top - 2.35, 0), QString(), true, 1);
        return true;
    }
    return false;
}

bool nuclearScene(Scene &s, const QString &id, const QVariantMap &v, double phase) {
    if (id != QLatin1String("halflife") && id != QLatin1String("activity") && id != QLatin1String("decayconst"))
        return false;
    Q_UNUSED(v);
    // A sample of 100 nuclei: over three half-lives, half, then half of
    // the rest, change colour; those just decayed send out a particle.
    const double halfLives = phase * 3;
    const double left = std::pow(0.5, halfLives);
    for (int i = 0; i < 100; ++i) {
        const double x = (i % 10) * 0.45 - 2.0, z = (i / 10) * 0.45 - 2.0;
        const bool decayed = scatter(i, 5) > left;
        s.dot(x, 0, z, 0.15, decayed ? QStringLiteral("#59606b") : QStringLiteral("#7fd36b"));
        const double since = (scatter(i, 5) - left);
        if (decayed && since < 0.05)
            s.arrow(v3(x, 0.2, z), v3(x, 0.2 + since * 30, z), amber, 0.02);
    }
    s.label(v3(0, 1.4, 0), QStringLiteral("t = %1·T½").arg(Sciences::formatScience(std::round(halfLives * 10) / 10)));
    s.label(v3(0, 1.0, 0), QStringLiteral("N = %1%·N₀").arg(Sciences::formatScience(std::round(left * 100))));
    return true;
}

// The colour universal indicator turns at this pH.
QString indicatorColor(double pH) {
    static const std::vector<std::pair<double, QColor>> stops = {
        {0, QColor("#d7263d")}, {3, QColor("#f0782a")}, {5, QColor("#f2d02b")}, {7, QColor("#3fae49")},
        {9, QColor("#2f9e9e")}, {11, QColor("#2f6fd6")}, {14, QColor("#6b3fa0")},
    };
    pH = std::clamp(pH, 0.0, 14.0);
    for (size_t i = 1; i < stops.size(); ++i) {
        if (pH <= stops[i].first) {
            const double t = (pH - stops[i - 1].first) / (stops[i].first - stops[i - 1].first);
            const QColor &a = stops[i - 1].second, &b = stops[i].second;
            return QColor::fromRgbF(a.redF() + (b.redF() - a.redF()) * t, a.greenF() + (b.greenF() - a.greenF()) * t,
                                    a.blueF() + (b.blueF() - a.blueF()) * t).name();
        }
    }
    return stops.back().second.name();
}

// A beaker with this much liquid in it, from 0 to 1.
void beaker(Scene &s, double x, double fill, const QString &liquid, double width = 1.1) {
    s.cylinder(v3(x, 0, 0), v3(x, 2.4, 0), width, "#dfe6ee", 0.18);
    s.cylinder(v3(x, 0, 0), v3(x, 0.03, 0), width, "#dfe6ee", 0.5);
    s.cylinder(v3(x, 0.03, 0), v3(x, 0.03 + 2.2 * std::clamp(fill, 0.02, 1.0), 0), width * 0.96, liquid, 0.6);
    for (int i = 1; i <= 4; ++i)
        s.line(v3(x + width * 0.7, 0.45 * i, width * 0.71), v3(x + width * 0.95, 0.45 * i, width * 0.3), "#dfe6ee", false, 1);
}

void chemistryScene(Scene &s, const QString &id, const QVariantMap &v, double phase) {
    const QString main = s.accent();
    if (id == QLatin1String("ph") || id == QLatin1String("poh")) {
        const double pH = id == QLatin1String("ph") ? number(v, "pH", 3) : 14 - number(v, "pOH", 11);
        beaker(s, 0, 0.6, indicatorColor(pH));
        // The indicator scale, with a marker at this pH.
        for (int i = 0; i <= 14; ++i)
            s.box(-2.8 + i * 0.4, -0.6, 1.4, 0.38, 0.1, 0.4, indicatorColor(i));
        s.arrow(v3(-2.8 + std::clamp(pH, 0.0, 14.0) * 0.4, -0.1, 1.4), v3(-2.8 + std::clamp(pH, 0.0, 14.0) * 0.4, -0.5, 1.4),
                "#ffffff", 0.03);
        s.label(v3(-2.8, -0.9, 1.4), QStringLiteral("0"));
        s.label(v3(0, -0.9, 1.4), QStringLiteral("7"));
        s.label(v3(2.8, -0.9, 1.4), QStringLiteral("14"));
        s.label(v3(0, 2.8, 0), QStringLiteral("pH = %1").arg(Sciences::formatScience(std::round(pH * 100) / 100)));
        return;
    }
    if (id == QLatin1String("dilution")) {
        const double va = std::max(1e-9, number(v, "va", 0.1)), vb = std::max(va, number(v, "vb", 0.4));
        const double strong = std::clamp(number(v, "cb", 0.5) / std::max(1e-12, number(v, "ca", 2)), 0.05, 1.0);
        beaker(s, -1.6, 0.9 * va / vb, "#c0392b", 0.9);
        const QColor weak = QColor::fromRgbF(0.75 + 0.2 * (1 - strong), 0.24 + 0.6 * (1 - strong), 0.17 + 0.6 * (1 - strong));
        beaker(s, 1.6, 0.9, weak.name(), 0.9);
        s.arrow(v3(-0.5, 1.4, 0), v3(0.5, 1.4, 0), main);
        s.label(v3(-1.6, 2.8, 0), QStringLiteral("c₁, V₁"));
        s.label(v3(1.6, 2.8, 0), QStringLiteral("c₂, V₂"));
        return;
    }
    if (id == QLatin1String("molarity") || id == QLatin1String("massmolarity") || id == QLatin1String("masspercent")) {
        beaker(s, 0, 0.65, "#4f8fd6");
        // Solute particles drifting in the water.
        for (int i = 0; i < 24; ++i) {
            const double a = 2 * pi * (std::sin(i * 12.9898) * 0.5 + 0.5) + phase * 2 * pi * (i % 2 ? 0.3 : -0.3);
            const double r = 0.8 * std::sqrt(std::fabs(std::sin(i * 78.233)));
            const double y = 0.2 + 1.1 * std::fabs(std::sin(i * 3.7 + phase * 2 * pi * 0.5));
            s.dot(r * std::cos(a), y, r * std::sin(a), 0.07, "#ffffff");
        }
        s.label(v3(0, 2.8, 0), id == QLatin1String("masspercent") ? QStringLiteral("w") : QStringLiteral("c"));
        return;
    }
    if (id == QLatin1String("moles")) {
        // A heap of molecules: each sphere one of very many.
        int k = 0;
        for (int layer = 0; layer < 4; ++layer) {
            const int side = 4 - layer;
            for (int i = 0; i < side; ++i) {
                for (int j = 0; j < side; ++j) {
                    const double x = (i - (side - 1) / 2.0) * 0.5, z = (j - (side - 1) / 2.0) * 0.5;
                    s.sphere(x, 0.25 + layer * 0.42, z, 0.24, k++ % 3 ? main : QStringLiteral("#f0403a"), 1, 6);
                }
            }
        }
        s.label(v3(0, 2.2, 0), QStringLiteral("n = m / M"));
        return;
    }
    if (id == QLatin1String("gasvolume")) {
        const double grow = 1 + 0.05 * std::sin(2 * pi * phase);
        s.sphere(0, 1.6, 0, 1.2 * grow, "#7fc8a9", 0.55);
        s.cylinder(v3(0, 0.35, 0), v3(0, 0.45, 0), 0.12, "#7fc8a9");
        s.line(v3(0, 0.35, 0), v3(0.3, -1, 0), grey, false, 1.2);
        for (int i = 0; i < 18; ++i) {
            const double a = i * 2.39996 + phase * 2 * pi;
            const double y = 1 - 2 * (i + 0.5) / 18, r = std::sqrt(1 - y * y) * 0.8;
            s.dot(r * std::cos(a), 1.6 + y * 0.8, r * std::sin(a), 0.06, "#ffffff");
        }
        s.label(v3(0, 3.1, 0), QStringLiteral("22.4 L / mol"));
    }
}

void physicsScene(Scene &s, const QString &id, const QVariantMap &v, double phase) {
    if (electricScene(s, id, v, phase))
        return;
    if (thermalScene(s, id, v, phase) || waveScene(s, id, v, phase) || nuclearScene(s, id, v, phase))
        return;
    const QString main = s.accent();

    if (id == QLatin1String("acceleration") || id == QLatin1String("velocity")
        || id == QLatin1String("displacement") || id == QLatin1String("force")
        || id == QLatin1String("kinetic")) {
        s.box(0, -0.03, 0, 9, 0.06, 2, grey, 0, 0.6);
        // Speeding up shows as a quadratic position, steady speed as linear.
        const bool accelerates = id != QLatin1String("velocity") && id != QLatin1String("kinetic");
        const double x = -3.5 + 7 * (accelerates ? phase * phase : phase);
        car(s, x, main);
        s.arrow(v3(x, 1.35, 0), v3(x + 1.4, 1.35, 0), green);
        s.label(v3(x + 0.7, 1.65, 0), QStringLiteral("v"), green);
        if (accelerates) {
            s.arrow(v3(x, 1.85, 0), v3(x + 0.9, 1.85, 0), amber);
            s.label(v3(x + 0.45, 2.15, 0), QStringLiteral("a"), amber);
        }
        if (id == QLatin1String("force")) {
            s.arrow(v3(x - 2, 0.5, 0), v3(x - 0.85, 0.5, 0), red);
            s.label(v3(x - 1.5, 0.8, 0), QStringLiteral("F"), red);
        }
        if (id == QLatin1String("kinetic"))
            s.label(v3(x, 2.0, 0), QStringLiteral("E = ½mv²"));
    } else if (id == QLatin1String("newton")) {
        const double fp = std::max(0.0, number(v, "Fp", 120)), fr = std::max(0.0, number(v, "Fr", 40));
        const double most = std::max({fp, fr, 1e-9});
        s.box(0, -0.03, 0, 7, 0.06, 2, grey, 0, 0.6);
        const double x = -1.5 + 3 * phase * phase * (fp >= fr ? 1 : -1);
        s.box(x, 0.5, 0, 1, 1, 1, main);
        s.arrow(v3(x - 0.5 - 2.2 * fp / most, 0.5, 0), v3(x - 0.5, 0.5, 0), red);
        s.arrow(v3(x + 0.5 + 2.2 * fr / most, 0.5, 0), v3(x + 0.5, 0.5, 0), amber);
        s.label(v3(x - 0.5 - 1.1 * fp / most, 0.85, 0), QStringLiteral("F₁"), red);
        s.label(v3(x + 0.5 + 1.1 * fr / most, 0.85, 0), QStringLiteral("F₂"), amber);
        s.arrow(v3(x, 1.3, 0), v3(x + (fp >= fr ? 0.9 : -0.9), 1.3, 0), green);
        s.label(v3(x, 1.6, 0), QStringLiteral("a"), green);
    } else if (id == QLatin1String("friction")) {
        s.box(0, -0.05, 0, 6, 0.1, 2.5, "#8a7560");
        s.box(0, 0.5, 0, 1.2, 1, 1, main);
        s.arrow(v3(-2.4, 0.5, 0), v3(-0.6, 0.5, 0), green);
        s.label(v3(-1.6, 0.85, 0), QStringLiteral("F_push"), green);
        s.arrow(v3(0.6, 0.06, 0), v3(1.9, 0.06, 0), red);
        s.label(v3(1.3, 0.35, 0), QStringLiteral("F = μN"), red);
        s.arrow(v3(0, 1, 0), v3(0, 2.2, 0), blue);
        s.label(v3(0.3, 1.8, 0), QStringLiteral("N"), blue);
    } else if (id == QLatin1String("normal")) {
        const double th = std::clamp(number(v, "th", 30), 0.0, 75.0) * pi / 180;
        const double base = 5, height = base * std::tan(th);
        s.extrude({{-base / 2, 0}, {base / 2, 0}, {-base / 2, height}}, 2.2, "#8a7560");
        // The block sits halfway up the slope, turned with it.
        const double nx = std::sin(th), ny = std::cos(th);
        const double bx = nx * 0.5, by = height / 2 + ny * 0.5;
        s.box(bx, by, 0, 1, 1, 1, main, -th * 180 / pi);
        // The forces on the near face, where the block can't hide them.
        const double front = 0.62;
        s.arrow(v3(bx, by, front), v3(bx, by - 1.8, front), red);
        s.label(v3(bx + 0.3, by - 1.6, front), QStringLiteral("mg"), red);
        s.arrow(v3(bx, by, front), v3(bx + nx * 1.6, by + ny * 1.6, front), blue);
        s.label(v3(bx + nx * 1.9, by + ny * 1.9, front), QStringLiteral("N"), blue);
        const double slide = 1.8 * std::sin(th);
        s.arrow(v3(bx, by, front), v3(bx + std::cos(th) * slide, by - std::sin(th) * slide, front), green);
        s.label(v3(bx + std::cos(th) * slide + 0.35, by - std::sin(th) * slide, front), QStringLiteral("mg·sin θ"), green);
        s.label(v3(base / 2 - 0.8, 0.25, 1.15), QStringLiteral("θ = %1°").arg(shortNumber(th * 180 / pi)));
    } else if (id == QLatin1String("freefall") || id == QLatin1String("potential")) {
        const double h = 4;
        s.grid(0, 4, 8);
        s.cylinder(v3(-1.2, 0, 0), v3(-1.2, h + 0.4, 0), 0.05, grey);
        for (int i = 0; i <= 8; ++i)
            s.line(v3(-1.2, h * i / 8, 0), v3(-1.0, h * i / 8, 0), grey);
        const double y = id == QLatin1String("freefall") ? 0.3 + (h - 0.3) * (1 - phase * phase) : h;
        s.sphere(0, y, 0, 0.3, main);
        if (id == QLatin1String("freefall")) {
            s.arrow(v3(0.6, y, 0), v3(0.6, y - 0.4 - 1.2 * phase, 0), green);
            s.label(v3(0.95, y - 0.4, 0), QStringLiteral("v"), green);
        } else {
            s.arrow(v3(0.6, y, 0), v3(0.6, y - 1.0, 0), red);
            s.label(v3(0.95, y - 0.5, 0), QStringLiteral("mg"), red);
        }
        measure(s, v3(-0.7, 0, 0), v3(-0.7, h, 0), QStringLiteral("h"));
    } else if (id == QLatin1String("magnitude")) {
        double ax = number(v, "ax", 3), ay = number(v, "ay", 2), az = number(v, "az", 6);
        const double size = std::max(1e-9, std::sqrt(ax * ax + ay * ay + az * az));
        ax *= 3 / size; ay *= 3 / size; az *= 3 / size;
        s.arrow(v3(0, 0, 0), v3(3.5, 0, 0), red, 0.025);
        s.arrow(v3(0, 0, 0), v3(0, 0, -3.5), green, 0.025);
        s.arrow(v3(0, 0, 0), v3(0, 3.5, 0), blue, 0.025);
        s.label(v3(3.7, 0, 0), QStringLiteral("x"), red);
        s.label(v3(0, 0, -3.7), QStringLiteral("y"), green);
        s.label(v3(0, 3.7, 0), QStringLiteral("z"), blue);
        s.grid(0, 7, 14);
        s.arrow(v3(0, 0, 0), v3(ax, az, -ay), main, 0.07);
        s.line(v3(ax, az, -ay), v3(ax, 0, -ay), QString(), true);
        s.line(v3(ax, 0, -ay), v3(ax, 0, 0), QString(), true);
        s.line(v3(ax, 0, -ay), v3(0, 0, -ay), QString(), true);
        s.label(v3(ax * 1.1, az * 1.1 + 0.2, -ay * 1.1), QStringLiteral("|a|"), main);
    } else if (id == QLatin1String("gravitation")) {
        const double m = std::max(1e-30, number(v, "ma", 6e24)), M = std::max(1e-30, number(v, "mb", 7e22));
        const double most = std::max(m, M);
        const double r1 = 0.4 + 0.9 * std::cbrt(m / most), r2 = 0.4 + 0.9 * std::cbrt(M / most);
        s.sphere(-2.5, 0, 0, r1, blue);
        s.sphere(2.5, 0, 0, r2, "#b8b8b8");
        s.arrow(v3(-2.5 + r1, 0, 0), v3(-2.5 + r1 + 1, 0, 0), red);
        s.arrow(v3(2.5 - r2, 0, 0), v3(2.5 - r2 - 1, 0, 0), red);
        s.line(v3(-2.5, -1.6, 0), v3(2.5, -1.6, 0), QString(), true);
        s.label(v3(0, -1.85, 0), QStringLiteral("r"));
        s.label(v3(-2.5, r1 + 0.35, 0), QStringLiteral("m₁"));
        s.label(v3(2.5, r2 + 0.35, 0), QStringLiteral("m₂"));
        s.label(v3(0, 0.35, 0), QStringLiteral("F"), red);
    } else if (id == QLatin1String("drag")) {
        s.sphere(0, 0, 0, 0.8, main);
        s.cylinder(v3(0, 0, 0), v3(1.8, 0, 0), 0.8, main, 1, 0);
        for (int i = -2; i <= 2; ++i) {
            for (int k = -1; k <= 1; k += 2) {
                const double y = i * 0.5, z = k * 0.6;
                const double bend = std::exp(-y * y) * 0.5;
                s.line(v3(-3.5, y, z), v3(-1.2, y + (y >= 0 ? bend : -bend), z), water);
                s.line(v3(-1.2, y + (y >= 0 ? bend : -bend), z), v3(2.5, y, z), water);
            }
        }
        s.arrow(v3(-3.8, 1.6, 0), v3(-2.2, 1.6, 0), water);
        s.label(v3(-3, 1.9, 0), QStringLiteral("v"), water);
        s.arrow(v3(1.9, 0, 0), v3(3.3, 0, 0), red);
        s.label(v3(2.6, 0.3, 0), QStringLiteral("F_d"), red);
    } else if (id == QLatin1String("buoyancy") || id == QLatin1String("hydrostatic") || id == QLatin1String("density")) {
        s.box(0, 1.5, 0, 4, 3, 3, water, 0, 0.3);
        if (id == QLatin1String("buoyancy")) {
            s.box(0, 1.6, 0, 1, 1, 1, main);
            s.arrow(v3(0, 2.1, 0), v3(0, 3.4, 0), green);
            s.label(v3(0.3, 3.1, 0), QStringLiteral("F_b"), green);
            s.arrow(v3(0, 1.1, 0), v3(0, 0.2, 0), red);
            s.label(v3(0.35, 0.4, 0), QStringLiteral("mg"), red);
        } else if (id == QLatin1String("hydrostatic")) {
            s.sphere(0.6, 0.8, 0, 0.12, main);
            measure(s, v3(0.6, 3, 0), v3(0.6, 0.8, 0), QStringLiteral("h"));
            for (int i = 0; i < 4; ++i) {
                const double a = i * pi / 2;
                s.arrow(v3(0.6 + 0.6 * std::cos(a), 0.8 + 0.6 * std::sin(a), 0),
                        v3(0.6 + 0.16 * std::cos(a), 0.8 + 0.16 * std::sin(a), 0), red, 0.025);
            }
            s.label(v3(-1.2, 3.25, 0), QStringLiteral("P₀"));
        } else {
            s.box(0, 1, 0, 1.2, 1.2, 1.2, main);
            s.label(v3(0, 1.9, 0), QStringLiteral("ρ = m / V"));
        }
    } else if (id == QLatin1String("pressure")) {
        s.box(0, -0.1, 0, 3, 0.2, 2, main);
        for (int i = -1; i <= 1; ++i) {
            for (int k = -1; k <= 1; k += 2)
                s.arrow(v3(i, 1.3, k * 0.5), v3(i, 0.05, k * 0.5), red, 0.03);
        }
        s.label(v3(0, 1.55, 0), QStringLiteral("F"), red);
        s.label(v3(1.7, 0, 1.1), QStringLiteral("A"));
    } else if (id == QLatin1String("hydraulic")) {
        const double as = std::max(1e-12, number(v, "As", 0.01)), al = std::max(1e-12, number(v, "Al", 0.2));
        const double ratio = std::sqrt(std::clamp(al / as, 1.0, 400.0));
        const double rs = 0.3, rl = std::min(1.6, rs * ratio);
        s.cylinder(v3(-2, 0, 0), v3(-2, 2.2, 0), rs, water, 0.45);
        s.cylinder(v3(1.5, 0, 0), v3(1.5, 2.2, 0), rl, water, 0.45);
        s.cylinder(v3(-2, 0.2, 0), v3(1.5, 0.2, 0), 0.2, water, 0.45);
        s.cylinder(v3(-2, 2.2, 0), v3(-2, 2.35, 0), rs, grey);
        s.cylinder(v3(1.5, 2.2, 0), v3(1.5, 2.35, 0), rl, grey);
        s.arrow(v3(-2, 3.6, 0), v3(-2, 2.4, 0), red);
        s.label(v3(-1.6, 3.3, 0), QStringLiteral("F₁"), red);
        s.arrow(v3(1.5, 2.4, 0), v3(1.5, 3.9, 0), green);
        s.label(v3(1.9, 3.6, 0), QStringLiteral("F₂"), green);
    } else if (id == QLatin1String("bernoulli")) {
        const double ha = number(v, "ha", 0), hb = number(v, "hb", 3);
        const double va = std::max(1e-9, number(v, "va", 2)), vb = std::max(1e-9, number(v, "vb", 6));
        const double rise = std::clamp(hb - ha, -3.0, 3.0);
        const double r1 = 0.6, r2 = std::clamp(0.6 * std::sqrt(va / vb), 0.15, 1.2);
        s.cylinder(v3(-3.5, 0, 0), v3(-1, 0, 0), r1, water, 0.5);
        s.cylinder(v3(-1, 0, 0), v3(1, rise, 0), r1, water, 0.5, r2);
        s.cylinder(v3(1, rise, 0), v3(3.5, rise, 0), r2, water, 0.5);
        const double flow = phase;
        for (int i = 0; i < 3; ++i) {
            const double x1 = -3.3 + std::fmod(flow * 0.8 + i * 0.8, 2.2);
            s.dot(x1, 0, 0, 0.08, "#ffffff");
            const double x2 = 1.2 + std::fmod(flow * 2.4 + i * 0.8, 2.2);
            s.dot(x2, rise, 0, 0.06, "#ffffff");
        }
        s.label(v3(-2.3, r1 + 0.35, 0), QStringLiteral("1"));
        s.label(v3(2.3, rise + r2 + 0.35, 0), QStringLiteral("2"));
        s.grid(-1.2, 8, 8);
    } else if (id == QLatin1String("pipeflow") || id == QLatin1String("hydraulicradius")) {
        s.cylinder(v3(-3, 0, 0), v3(3, 0, 0), 0.8, water, 0.35);
        if (id == QLatin1String("pipeflow")) {
            for (int i = 0; i < 9; ++i) {
                const double y = std::sin(i * 2.4) * 0.5, z = std::cos(i * 2.4) * 0.5;
                const double x = -2.8 + std::fmod(phase * 5.6 + i * 0.62, 5.6);
                s.dot(x, y, z, 0.07, "#ffffff");
            }
            s.arrow(v3(-1, 1.3, 0), v3(1, 1.3, 0), green);
            s.label(v3(0, 1.6, 0), QStringLiteral("v"), green);
        } else {
            s.cylinder(v3(3, 0, 0), v3(3.02, 0, 0), 0.8, water, 0.8);
            s.label(v3(3.2, 0, 1), QStringLiteral("R = A / P"));
        }
        measure(s, v3(-3, -0.8, 0), v3(-3, 0.8, 0), QStringLiteral("d"));
    } else if (id == QLatin1String("froude")) {
        s.extrude({{-1.4, 0}, {1.4, 0}, {1.4, 1.4}, {1.25, 1.4}, {1.25, 0.15}, {-1.25, 0.15}, {-1.25, 1.4},
                   {-1.4, 1.4}}, 6, grey);
        QVariantList vertices, faces;
        const int n = 24;
        for (int i = 0; i <= n; ++i) {
            const double z = -3 + 6.0 * i / n;
            const double y = 0.9 + 0.12 * std::sin(z * 2 - phase * 2 * pi);
            vertices << QVariant(v3(-1.25, y, z)) << QVariant(v3(1.25, y, z));
        }
        for (int i = 0; i < n; ++i)
            faces << QVariant(QVariantList{2 * i, 2 * i + 1, 2 * i + 3, 2 * i + 2});
        s.mesh(vertices, faces, water, 0.7);
        s.arrow(v3(0, 1.6, -1.5), v3(0, 1.6, 1), green);
        s.label(v3(0.3, 1.9, 0), QStringLiteral("v"), green);
        measure(s, v3(1.6, 0.15, 3), v3(1.6, 0.9, 3), QStringLiteral("L"));
    } else if (id == QLatin1String("knudsen")) {
        s.box(0, 0, 0, 4, 2.4, 2.4, grey, 0, 0.18);
        for (int i = 0; i < 40; ++i) {
            const double x = std::fmod(std::sin(i * 12.9898) * 43758.5453, 1.0);
            const double y = std::fmod(std::sin(i * 78.233) * 12345.678, 1.0);
            const double z = std::fmod(std::sin(i * 37.719) * 24634.633, 1.0);
            s.dot(x * 1.9, y * 1.1, z * 1.1, 0.06, main);
        }
        s.line(v3(-1.5, 0.3, 0), v3(-0.6, 0.8, 0), amber, true);
        s.label(v3(-1.05, 0.75, 0), QStringLiteral("λ"), amber);
        measure(s, v3(-2, -1.4, 1.2), v3(2, -1.4, 1.2), QStringLiteral("L"));
    } else if (id == QLatin1String("mach")) {
        const double M = number(v, "M", 2);
        s.cylinder(v3(-1.6, 0, 0), v3(0.8, 0, 0), 0.25, main);
        s.cylinder(v3(0.8, 0, 0), v3(1.6, 0, 0), 0.25, main, 1, 0);
        s.extrude({{-1.1, 0}, {0.1, 0}, {-0.6, 0}}, 2.2, main);
        s.box(-0.4, 0, 0, 0.6, 0.04, 2.2, main);
        if (M > 1) {
            const double half = std::asin(1 / M);
            const double len = 4.5;
            const double radius = std::min(len * std::tan(half), 4.0);
            s.cylinder(v3(1.6 - len, 0, 0), v3(1.6, 0, 0), radius, "#ffffff", 0.18, 0);
            s.label(v3(-2, radius * 0.6, 0), QStringLiteral("μ = %1°").arg(shortNumber(half * 180 / pi)));
        }
        s.arrow(v3(1.9, 0.6, 0), v3(3.2, 0.6, 0), green);
        s.label(v3(2.5, 0.9, 0), QStringLiteral("M = %1").arg(shortNumber(M)), green);
    } else if (id == QLatin1String("angular") || id == QLatin1String("inertia") || id == QLatin1String("rotational")) {
        const double angle = 2 * pi * phase;
        s.cylinder(v3(0, 0, 0), v3(0, 0.3, 0), 2, main);
        s.cylinder(v3(0, -0.6, 0), v3(0, 0.9, 0), 0.08, grey);
        s.line(v3(0, 0.31, 0), v3(2 * std::cos(angle), 0.31, -2 * std::sin(angle)), "#ffffff", false, 2.5);
        s.sphere(2 * std::cos(angle), 0.45, -2 * std::sin(angle), 0.13, amber);
        s.arrow(v3(0, 0.9, 0), v3(0, 1.9, 0), green);
        s.label(v3(0.3, 1.7, 0), QStringLiteral("ω"), green);
        if (id == QLatin1String("inertia"))
            measure(s, v3(0, 0.32, 0), v3(0, 0.32, 2), QStringLiteral("r"));
    } else if (id == QLatin1String("pendulum")) {
        const double swing = 0.45 * std::cos(2 * pi * phase);
        const double L = 3.5;
        s.box(0, L + 0.1, 0, 2.4, 0.15, 0.6, grey);
        const double bx = L * std::sin(swing), by = L - L * std::cos(swing);
        s.line(v3(0, L, 0), v3(bx, by, 0), QString(), false, 2);
        s.sphere(bx, by, 0, 0.3, main);
        s.line(v3(0, L, 0), v3(0, -0.2, 0), QString(), true, 1);
        s.label(v3(bx / 2 + 0.3, (L + by) / 2, 0), QStringLiteral("L"));
        s.grid(-0.4, 4, 8);
    } else if (id == QLatin1String("reduced")) {
        const double ma = std::max(1e-30, number(v, "ma", 2)), mb = std::max(1e-30, number(v, "mb", 6));
        const double most = std::max(ma, mb);
        const double ra = 0.3 + 0.5 * std::cbrt(ma / most), rb = 0.3 + 0.5 * std::cbrt(mb / most);
        const double share = mb / (ma + mb);
        const double turn = 2 * pi * phase;
        const double xa = -4 * share, xb = 4 * (1 - share);
        const auto spin = [&](double x) { return v3(x * std::cos(turn), 0, -x * std::sin(turn)); };
        s.cylinder(spin(xa), spin(xb), 0.05, grey);
        s.sphere(xa * std::cos(turn), 0, -xa * std::sin(turn), ra, blue);
        s.sphere(xb * std::cos(turn), 0, -xb * std::sin(turn), rb, red);
        s.cylinder(v3(0, -0.8, 0), v3(0, 0.8, 0), 0.03, amber);
        s.label(v3(0, 1.05, 0), QStringLiteral("CM"), amber);
    } else if (id == QLatin1String("work")) {
        const double th = std::clamp(number(v, "th", 30), -89.0, 89.0) * pi / 180;
        s.box(0, -0.03, 0, 9, 0.06, 2, grey, 0, 0.6);
        const double x = -3 + 5 * phase;
        s.box(x, 0.5, 0, 1, 1, 1, main);
        s.arrow(v3(x + 0.5, 0.5, 0), v3(x + 0.5 + 1.8 * std::cos(th), 0.5 + 1.8 * std::sin(th), 0), red);
        s.label(v3(x + 0.6 + 1.9 * std::cos(th), 0.75 + 1.9 * std::sin(th), 0), QStringLiteral("F"), red);
        s.line(v3(x + 0.5, 0.5, 0), v3(x + 2.4, 0.5, 0), QString(), true);
        s.label(v3(x + 1.3, 0.62, 0.6), QStringLiteral("θ"));
        measure(s, v3(-3, 0.02, 1.2), v3(2, 0.02, 1.2), QStringLiteral("d"));
    } else if (id == QLatin1String("impulse")) {
        // A ball meeting a bat, then flying off faster.
        const double x = phase < 0.4 ? -3 + 7.5 * phase : 0 + (phase - 0.4) * 8;
        s.box(0.45, 0.8, 0, 0.25, 1.6, 0.5, "#8a7560", phase < 0.45 && phase > 0.35 ? -15 : 0);
        s.sphere(x, 0.8, 0, 0.25, main);
        if (phase > 0.35 && phase < 0.5) {
            s.arrow(v3(0.5, 0.8, 0.6), v3(-0.8, 0.8, 0.6), red);
            s.label(v3(-0.2, 1.1, 0.6), QStringLiteral("F·t"), red);
        }
        s.grid(0, 8, 8);
    } else if (id == QLatin1String("refraction") || id == QLatin1String("brewster")) {
        const double n1 = id == QLatin1String("brewster") ? number(v, "na", 1) : 1;
        const double n2 = id == QLatin1String("brewster") ? number(v, "nb", 1.5)
            : std::max(1.0, number(v, "n", 1.5));
        const double incidence = id == QLatin1String("brewster") ? std::atan(n2 / n1) : pi / 4;
        const double sinOut = std::clamp(n1 * std::sin(incidence) / n2, -1.0, 1.0);
        const double out = std::asin(sinOut);
        s.box(0, -1, 0, 6, 2, 2.4, "#9ad0f5", 0, 0.32);
        const double l = 2.6;
        const QVariantList hit = v3(0, 0, 0);
        s.cylinder(v3(-l * std::sin(incidence), l * std::cos(incidence), 0), hit, 0.05, amber);
        s.cylinder(hit, v3(1.8 * std::sin(out), -1.8 * std::cos(out), 0), 0.05, amber, 0.8);
        if (id == QLatin1String("brewster")) {
            s.cylinder(hit, v3(l * std::sin(incidence), l * std::cos(incidence), 0), 0.03, amber, 0.5);
            s.label(v3(l * std::sin(incidence) * 0.8, l * std::cos(incidence) * 0.8 + 0.3, 0),
                    QCoreApplication::translate("Sciences", "polarized"));
        }
        s.line(v3(0, 2.4, 0), v3(0, -2, 0), QString(), true);
        s.label(v3(-0.5, 1.3, 0.2), QStringLiteral("θ₁ = %1°").arg(shortNumber(incidence * 180 / pi)));
        s.label(v3(0.6, -1.2, 0.2), QStringLiteral("θ₂ = %1°").arg(shortNumber(out * 180 / pi)));
        s.label(v3(2.5, 0.25, 1.2), QStringLiteral("n = %1").arg(shortNumber(n2)));
    } else if (id == QLatin1String("malus")) {
        const double th = number(v, "th", 30) * pi / 180;
        const double share = std::pow(std::cos(th), 2);
        s.cylinder(v3(-4, 0, 0), v3(-1.5, 0, 0), 0.25, amber, 0.9);
        s.cylinder(v3(-1.5, 0, 0), v3(1.5, 0, 0), 0.25, amber, 0.55);
        s.cylinder(v3(1.5, 0, 0), v3(4, 0, 0), 0.25, amber, std::max(0.06, 0.55 * share));
        for (int k = 0; k < 2; ++k) {
            const double x = k == 0 ? -1.5 : 1.5;
            const double turn = k == 0 ? 0 : th;
            s.cylinder(v3(x - 0.04, 0, 0), v3(x + 0.04, 0, 0), 1.2, grey, 0.45);
            for (int i = -3; i <= 3; ++i) {
                const double off = i * 0.28;
                const double half = std::sqrt(std::max(0.0, 1.1 * 1.1 - off * off));
                s.line(v3(x + 0.05, off * std::sin(turn) * -1 + half * std::cos(turn),
                          off * std::cos(turn) + half * std::sin(turn)),
                       v3(x + 0.05, off * std::sin(turn) * -1 - half * std::cos(turn),
                          off * std::cos(turn) - half * std::sin(turn)), "#ffffff", false, 1);
            }
        }
        s.label(v3(1.5, 1.5, 0), QStringLiteral("θ = %1°").arg(shortNumber(th * 180 / pi)));
        s.label(v3(3, 0.6, 0), QStringLiteral("I = %1% I₀").arg(shortNumber(share * 100)));
    } else if (id == QLatin1String("resolution") || id == QLatin1String("aperture")) {
        s.cylinder(v3(-3, 0, 0), v3(1, 0, 0), 0.7, main);
        s.cylinder(v3(1, 0, 0), v3(1.05, 0, 0), 0.68, "#9ad0f5", 0.7);
        s.cylinder(v3(-3.5, 0, 0), v3(-3, 0, 0), 0.2, grey);
        measure(s, v3(1.2, -0.7, 0), v3(1.2, 0.7, 0), QStringLiteral("D"));
        if (id == QLatin1String("resolution")) {
            s.sphere(5, 0.6, 0, 0.12, "#fff3b0");
            s.sphere(5, -0.6, 0, 0.12, "#fff3b0");
            s.line(v3(1, 0, 0), v3(5, 0.6, 0), "#fff3b0", true, 1);
            s.line(v3(1, 0, 0), v3(5, -0.6, 0), "#fff3b0", true, 1);
            s.label(v3(2.6, 0, 0), QStringLiteral("θ"));
        } else {
            s.label(v3(1.4, 1.0, 0), QStringLiteral("A"));
        }
    } else if (id == QLatin1String("stress") || id == QLatin1String("strain") || id == QLatin1String("poisson")) {
        const double stretch = id == QLatin1String("poisson") ? 1.25 : 1.15;
        const double thin = id == QLatin1String("poisson") ? 0.85 : 1;
        s.box(0, 0, 0, 4 * stretch, 0.8 * thin, 0.8 * thin, main);
        s.box(0, 0, 0, 4, 0.8, 0.8, "#ffffff", 0, 0.12);
        s.arrow(v3(2 * stretch, 0, 0), v3(2 * stretch + 1.2, 0, 0), red);
        s.arrow(v3(-2 * stretch, 0, 0), v3(-2 * stretch - 1.2, 0, 0), red);
        s.label(v3(2 * stretch + 0.8, 0.35, 0), QStringLiteral("F"), red);
        if (id == QLatin1String("strain"))
            measure(s, v3(-2, -0.7, 0), v3(2, -0.7, 0), QStringLiteral("L₀"));
        else if (id == QLatin1String("stress"))
            s.label(v3(-2 * stretch, 0.75, 0), QStringLiteral("A"));
        else
            s.label(v3(0, 0.75, 0), QStringLiteral("ε_a → , ε_t ↓"));
    } else if (id == QLatin1String("emc")) {
        s.sphere(0, 0, 0, 0.5, main);
        const double grow = 0.7 + 0.5 * phase;
        s.sphere(0, 0, 0, grow, amber, 0.18);
        s.sphere(0, 0, 0, grow * 1.6, amber, 0.08);
        for (int i = 0; i < 8; ++i) {
            const double a = 2 * pi * i / 8;
            s.arrow(v3(0.9 * std::cos(a), 0.9 * std::sin(a), 0),
                    v3((1.6 + phase) * std::cos(a), (1.6 + phase) * std::sin(a), 0), amber, 0.035);
        }
        s.label(v3(0, -0.95, 0.6), QStringLiteral("m"));
        s.label(v3(0, 2.6, 0), QStringLiteral("E = mc²"), amber);
    } else if (id == QLatin1String("contraction")) {
        const double Lz = std::max(1e-12, number(v, "Lz", 100));
        const double L = std::clamp(number(v, "L", 60) / Lz, 0.05, 1.0);
        const double len = 5 * L;
        const double x = -2 + 4 * phase;
        s.cylinder(v3(x - len / 2, 0, 0), v3(x + len / 2 - 0.6 * L, 0, 0), 0.5, main);
        s.cylinder(v3(x + len / 2 - 0.6 * L, 0, 0), v3(x + len / 2, 0, 0), 0.5, main, 1, 0);
        s.box(x - len / 2 + 0.3 * L, 0, 0, 0.5 * L, 0.06, 2, main);
        s.box(x, 0, 0, 5, 1, 1, "#ffffff", 0, 0.1);
        s.arrow(v3(x + len / 2 + 0.3, 0.8, 0), v3(x + len / 2 + 1.6, 0.8, 0), green);
        s.label(v3(x + len / 2 + 1, 1.1, 0), QStringLiteral("v"), green);
        s.label(v3(x, -1, 0), QStringLiteral("L = %1·L₀").arg(shortNumber(L)));
    } else if (id == QLatin1String("lightning")) {
        s.grid(0, 10, 10);
        for (int i = 0; i < 6; ++i)
            s.sphere(-3 + std::cos(i * 1.7) * 1.1, 5 + std::sin(i * 2.3) * 0.3, std::sin(i * 1.3) * 0.6,
                     0.8, "#7d8590");
        const std::vector<std::pair<double, double>> bolt = {{-3, 4.5}, {-2.6, 3.4}, {-3.2, 2.5},
                                                             {-2.7, 1.4}, {-3.1, 0}};
        if (phase < 0.25 || (phase > 0.35 && phase < 0.4)) {
            for (int i = 0; i + 1 < int(bolt.size()); ++i)
                s.cylinder(v3(bolt[i].first, bolt[i].second, 0), v3(bolt[i + 1].first, bolt[i + 1].second, 0),
                           0.06, "#fff3b0");
        }
        // The thunder's sound front spreading out from the strike.
        const double front = 7 * phase;
        if (front > 0.2)
            s.items.push_back(QVariantMap{{"type", "torus"}, {"center", v3(-3.1, 0.05, 0)}, {"radius", front},
                                          {"tube", 0.04}, {"color", amber}, {"alpha", std::max(0.1, 1 - phase)}});
        s.cylinder(v3(3.5, 0, 0), v3(3.5, 0.9, 0), 0.15, main);
        s.sphere(3.5, 1.1, 0, 0.18, main);
        measure(s, v3(-3.1, 0.05, 0.8), v3(3.5, 0.05, 0.8), QStringLiteral("d"));
    }
}
}

Sciences::Sciences(QObject *parent) : QObject(parent) {}

QVariantList Sciences::calculators(const QString &field) const {
    QVariantList list;
    for (const Calculator &calculator : catalog()) {
        if (field != QLatin1String(calculator.field))
            continue;
        list << QVariantMap{
            {"id", calculator.id},
            {"group", tr(calculator.group)},
            {"name", tr(calculator.name)},
            {"formula", QString::fromUtf8(calculator.formula)},
            {"solvable", QString::fromLatin1(calculator.equation).size() > 0},
            {"animated", calculator.animated},
            // The English names too, so "ohm" finds Закон Ома.
            {"search", QStringLiteral("%1 %2 %3").arg(QString::fromUtf8(calculator.name),
                                                      QString::fromUtf8(calculator.group),
                                                      QString::fromLatin1(calculator.id))},
        };
    }
    return list;
}

QVariantMap Sciences::calculator(const QString &id) const {
    const Calculator *calculator = find(id);
    if (!calculator)
        return {};
    QVariantList variables, outputs;
    for (const Var &var : calculator->variables) {
        variables << QVariantMap{{"id", var.id}, {"symbol", QString::fromUtf8(var.symbol)},
                                 {"name", tr(var.name)}, {"unit", QString::fromUtf8(var.unit)},
                                 {"text", QString::fromUtf8(var.text)}};
    }
    for (const Output &output : calculator->outputs) {
        outputs << QVariantMap{{"symbol", QString::fromUtf8(output.symbol)}, {"name", tr(output.name)},
                               {"unit", QString::fromUtf8(output.unit)}};
    }
    return {
        {"id", calculator->id},
        {"group", tr(calculator->group)},
        {"name", tr(calculator->name)},
        {"formula", QString::fromUtf8(calculator->formula)},
        {"solvable", QString::fromLatin1(calculator->equation).size() > 0},
        {"animated", calculator->animated},
        {"unknown", calculator->unknown},
        {"variables", variables},
        {"outputs", outputs},
    };
}

double Sciences::findRoot(const std::function<double(double)> &f, Range range) {
    std::vector<double> grid;
    if (range == Range::Angle) {
        for (int i = 0; i <= 720; ++i)
            grid.push_back(i * 0.25);
    } else {
        std::vector<double> positive;
        // 10⁻⁴⁵ to 10⁴⁵: an electron's mass is 9.1 × 10⁻³¹ kg.
        for (int k = -450; k <= 450; ++k)
            positive.push_back(std::pow(10.0, k * 0.1));
        if (range == Range::Signed) {
            for (auto it = positive.rbegin(); it != positive.rend(); ++it)
                grid.push_back(-*it);
            grid.push_back(0);
        }
        grid.insert(grid.end(), positive.begin(), positive.end());
    }

    std::vector<double> roots;
    double previousX = grid[0];
    double previous = f(previousX);
    if (previous == 0)
        roots.push_back(previousX);
    for (size_t i = 1; i < grid.size(); ++i) {
        const double x = grid[i];
        const double value = f(x);
        if (value == 0) {
            roots.push_back(x);
        } else if (std::isfinite(previous) && std::isfinite(value) && previous != 0
                   && std::signbit(previous) != std::signbit(value)) {
            double low = previousX, high = x, lowValue = previous;
            for (int k = 0; k < 200; ++k) {
                const double middle = low + (high - low) / 2;
                if (middle <= low || middle >= high)
                    break;
                const double m = f(middle);
                if (!std::isfinite(m))
                    break;
                if (std::signbit(m) == std::signbit(lowValue)) {
                    low = middle;
                    lowValue = m;
                } else {
                    high = middle;
                }
            }
            const double root = std::fabs(f(low)) <= std::fabs(f(high)) ? low : high;
            // A sign change across a pole, as 1/x has at zero, leaves |f|
            // large where a real root leaves it small.
            if (std::fabs(f(root)) <= std::min(std::fabs(previous), std::fabs(value)))
                roots.push_back(root);
        }
        previousX = x;
        previous = value;
    }
    if (roots.empty())
        return notANumber;
    if (range == Range::Signed) {
        // The root nearest zero, and the positive one of a ± pair.
        std::sort(roots.begin(), roots.end(), [](double a, double b) {
            const double fa = std::fabs(a), fb = std::fabs(b);
            if (std::fabs(fa - fb) > 1e-9 * std::max(fa, fb))
                return fa < fb;
            return a > b;
        });
        return roots.front();
    }
    return *std::min_element(roots.begin(), roots.end());
}

namespace {
struct UnitChoice {
    const char *symbol;
    double factor;   // SI units in one of this unit.
};

// Other units a quantity can be typed in, by its SI unit. Prefixed units
// (mA, kΩ, µF…) cover electricity, everyday ones the rest.
const std::vector<UnitChoice> &choicesFor(const QString &unit) {
    static const QHash<QString, std::vector<UnitChoice>> table = {
        {"m", {{"m", 1}, {"nm", 1e-9}, {"µm", 1e-6}, {"mm", 1e-3}, {"cm", 1e-2}, {"km", 1e3}, {"in", 0.0254},
               {"ft", 0.3048}, {"mi", 1609.344}}},
        {"s", {{"s", 1}, {"ns", 1e-9}, {"µs", 1e-6}, {"ms", 1e-3}, {"min", 60}, {"h", 3600}, {"day", 86400}}},
        {"kg", {{"kg", 1}, {"mg", 1e-6}, {"g", 1e-3}, {"t", 1e3}, {"lb", 0.45359237}, {"u", 1.66053906660e-27}}},
        {"m/s", {{"m/s", 1}, {"km/h", 1 / 3.6}, {"mph", 0.44704}, {"kn", 1852.0 / 3600}, {"ft/s", 0.3048},
                 {"c", 299792458}}},
        {"m/s²", {{"m/s²", 1}, {"g₀", 9.80665}, {"cm/s²", 0.01}}},
        {"N", {{"N", 1}, {"mN", 1e-3}, {"kN", 1e3}, {"MN", 1e6}, {"kgf", 9.80665}, {"lbf", 4.4482216152605}}},
        {"J", {{"J", 1}, {"mJ", 1e-3}, {"kJ", 1e3}, {"MJ", 1e6}, {"cal", 4.184}, {"kcal", 4184}, {"Wh", 3600},
               {"kWh", 3.6e6}, {"eV", 1.602176634e-19}}},
        {"W", {{"W", 1}, {"mW", 1e-3}, {"kW", 1e3}, {"MW", 1e6}, {"hp", 745.69987158227}}},
        {"Pa", {{"Pa", 1}, {"hPa", 100}, {"kPa", 1e3}, {"MPa", 1e6}, {"bar", 1e5}, {"atm", 101325},
                {"psi", 6894.757293168}, {"mmHg", 133.322387415}}},
        {"m²", {{"m²", 1}, {"mm²", 1e-6}, {"cm²", 1e-4}, {"km²", 1e6}, {"ha", 1e4}}},
        {"m³", {{"m³", 1}, {"mL", 1e-6}, {"L", 1e-3}, {"cm³", 1e-6}, {"gal", 3.785411784e-3}}},
        {"m³/s", {{"m³/s", 1}, {"L/s", 1e-3}, {"L/min", 1e-3 / 60}, {"m³/h", 1 / 3600.0}}},
        {"kg/m³", {{"kg/m³", 1}, {"g/cm³", 1000}, {"g/L", 1}}},
        {"rad/s", {{"rad/s", 1}, {"rpm", 2 * pi / 60}, {"°/s", pi / 180}}},
        {"rad", {{"rad", 1}, {"°", pi / 180}, {"turn", 2 * pi}}},
        {"°", {{"°", 1}, {"rad", 180 / pi}}},
        {"Hz", {{"Hz", 1}, {"kHz", 1e3}, {"MHz", 1e6}, {"GHz", 1e9}}},
        {"V", {{"V", 1}, {"µV", 1e-6}, {"mV", 1e-3}, {"kV", 1e3}, {"MV", 1e6}}},
        {"A", {{"A", 1}, {"µA", 1e-6}, {"mA", 1e-3}, {"kA", 1e3}}},
        {"Ω", {{"Ω", 1}, {"mΩ", 1e-3}, {"kΩ", 1e3}, {"MΩ", 1e6}}},
        {"C", {{"C", 1}, {"nC", 1e-9}, {"µC", 1e-6}, {"mC", 1e-3}, {"e", 1.602176634e-19}, {"mAh", 3.6}}},
        {"F", {{"F", 1}, {"pF", 1e-12}, {"nF", 1e-9}, {"µF", 1e-6}, {"mF", 1e-3}}},
        {"H", {{"H", 1}, {"µH", 1e-6}, {"mH", 1e-3}}},
        {"T", {{"T", 1}, {"µT", 1e-6}, {"mT", 1e-3}, {"G", 1e-4}}},
        {"Wb", {{"Wb", 1}, {"µWb", 1e-6}, {"mWb", 1e-3}}},
        {"N/C", {{"N/C", 1}, {"kN/C", 1e3}, {"MN/C", 1e6}}},
        {"W/m²", {{"W/m²", 1}, {"mW/m²", 1e-3}, {"kW/m²", 1e3}}},
        {"K", {{"K", 1}}},
        {"g", {{"g", 1}, {"mg", 1e-3}, {"kg", 1e3}}},
        {"mol", {{"mol", 1}, {"mmol", 1e-3}}},
        {"L", {{"L", 1}, {"mL", 1e-3}, {"m³", 1e3}}},
        {"mol/L", {{"mol/L", 1}, {"mmol/L", 1e-3}}},
    };
    static const std::vector<UnitChoice> none;
    const auto it = table.constFind(unit);
    return it == table.constEnd() ? none : *it;
}

double factorOf(const QString &unit, const QString &choice) {
    for (const UnitChoice &option : choicesFor(unit)) {
        if (choice == QString::fromUtf8(option.symbol))
            return option.factor;
    }
    return 1;
}

QString chosenSymbol(const QString &unit, const QString &choice) {
    for (const UnitChoice &option : choicesFor(unit)) {
        if (choice == QString::fromUtf8(option.symbol))
            return choice;
    }
    return unit;
}

QString withUnit(const QString &number, const QString &unit) {
    if (unit.isEmpty())
        return number;
    if (unit == QStringLiteral("°") || unit == QStringLiteral("%") || unit == QStringLiteral("″"))
        return number + unit;
    return number + QLatin1Char(' ') + unit;
}

QVariantMap step(const QString &label, const QString &text) {
    return {{"label", label}, {"text", text}};
}
}

QVariantList Sciences::unitChoices(const QString &unit) const {
    QVariantList list;
    for (const UnitChoice &option : choicesFor(unit))
        list << QString::fromUtf8(option.symbol);
    return list;
}

double Sciences::unitFactor(const QString &unit, const QString &choice) {
    return factorOf(unit, choice);
}

QString Sciences::inUnit(double value, const QString &unit, const QString &choice) const {
    return plainScience(value / factorOf(unit, choice));
}

QVariantMap Sciences::solve(const QString &id, const QVariantMap &texts, const QString &unknown,
                            const QVariantMap &units) const {
    QVariantMap result{{"ok", false}};
    const Calculator *calculator = find(id);
    if (!calculator) {
        result.insert(QStringLiteral("error"), tr(N("Unknown calculator")));
        return result;
    }
    const QStringList ids = variableIds(*calculator);
    const bool solvable = QString::fromLatin1(calculator->equation).size() > 0;
    const int unknownIndex = solvable ? ids.indexOf(unknown) : -1;
    if (solvable && unknownIndex < 0) {
        result.insert(QStringLiteral("error"), tr(N("Pick what to solve for")));
        return result;
    }

    std::vector<double> values(ids.size(), notANumber);
    QVariantMap errors;
    QStringList conversions;
    for (int i = 0; i < ids.size(); ++i) {
        if (i == unknownIndex)
            continue;
        const QString text = texts.value(ids[i]).toString().trimmed();
        if (text.isEmpty()) {
            errors.insert(ids[i], tr(N("Enter a value")));
            continue;
        }
        QString body = text;
        body.replace(QChar(0x00D7), QLatin1Char('*')).replace(QChar(0x00B7), QLatin1Char('*'));
        // A decimal comma, as typed on a Spanish or Russian keyboard.
        if (!body.contains(QLatin1Char('.')) && body.count(QLatin1Char(',')) == 1)
            body.replace(QLatin1Char(','), QLatin1Char('.'));
        const Expression expression = Expression::compile(body);
        double typed = expression.isValid() ? expression.evaluate() : notANumber;
        // A molar mass may be given as the formula: H2O is 18.015 g/mol.
        if (!expression.isValid() && QString::fromUtf8(calculator->variables[i].unit) == QStringLiteral("g/mol")) {
            bool known = false;
            const double mass = Chemistry::molarMassOf(text, &known);
            if (known) {
                typed = mass;
                conversions << QStringLiteral("M(%1) = %2 g/mol").arg(Chemistry::prettyFormula(text), formatScience(mass));
            }
        }
        if (!expression.isValid() && !std::isfinite(typed)) {
            errors.insert(ids[i], expression.error());
            continue;
        }
        if (!std::isfinite(typed)) {
            errors.insert(ids[i], tr(N("Not a number")));
            continue;
        }
        // Into the formula's own unit: 90 km/h is 25 m/s.
        const QString unit = QString::fromUtf8(calculator->variables[i].unit);
        const QString choice = units.value(ids[i]).toString();
        const double factor = factorOf(unit, choice);
        const double value = typed * factor;
        if (calculator->variables[i].range == Range::Positive && !(value > 0)) {
            errors.insert(ids[i], tr(N("Must be greater than zero")));
            continue;
        }
        if (factor != 1)
            conversions << QStringLiteral("%1 = %2").arg(withUnit(formatScience(typed), chosenSymbol(unit, choice)),
                                                       withUnit(formatScience(value), unit));
        values[i] = value;
    }
    result.insert(QStringLiteral("errors"), errors);

    QVariantMap numbers;
    for (int i = 0; i < ids.size(); ++i) {
        if (std::isfinite(values[i]))
            numbers.insert(ids[i], values[i]);
    }
    result.insert(QStringLiteral("numbers"), numbers);
    if (!errors.isEmpty()) {
        result.insert(QStringLiteral("error"), tr(N("Fix the highlighted values")));
        return result;
    }

    // Symbols for the formula, values for when the numbers go in; angles
    // keep their degree sign.
    const FormulaSteps::Namer symbolOf = [&](int i) {
        return i >= 0 && i < int(calculator->variables.size()) ? QString::fromUtf8(calculator->variables[i].symbol)
                                                               : QStringLiteral("?");
    };
    const FormulaSteps::Namer valueOf = [&](int i) {
        if (i < 0 || i >= int(values.size()))
            return QStringLiteral("?");
        if (i == unknownIndex && !std::isfinite(values[i]))
            return symbolOf(i);
        const QString number = formatScience(values[i]);
        return calculator->variables[i].range == Range::Angle ? number + QStringLiteral("°") : number;
    };

    QVariantList steps;
    if (!conversions.isEmpty())
        steps << step(tr(N("Convert")), conversions.join(QStringLiteral(", ")));

    if (solvable) {
        const QString equation = QString::fromLatin1(calculator->equation);
        const int equals = equation.indexOf(QLatin1Char('='));
        const Expression left = Expression::compile(equation.left(equals), ids, true);
        const Expression right = Expression::compile(equation.mid(equals + 1), ids, true);
        if (!left.isValid() || !right.isValid()) {
            result.insert(QStringLiteral("error"), left.isValid() ? right.error() : left.error());
            return result;
        }
        std::vector<double> work = values;
        const auto f = [&](double x) {
            work[unknownIndex] = x;
            return left.evaluate(work.data()) - right.evaluate(work.data());
        };
        double root = findRoot(f, calculator->variables[unknownIndex].range);
        // A signed answer that is zero but for rounding, as a listener
        // standing still comes out at 2 × 10⁻¹⁰ m/s, is zero.
        if (std::isfinite(root) && root != 0 && calculator->variables[unknownIndex].range == Range::Signed) {
            work[unknownIndex] = 0;
            const double scale = std::fabs(left.evaluate(work.data())) + std::fabs(right.evaluate(work.data()));
            const double atZero = f(0);
            if (std::isfinite(atZero) && std::isfinite(scale) && std::fabs(atZero) <= 1e-9 * scale)
                root = 0;
        }

        const QString unit = QString::fromUtf8(calculator->variables[unknownIndex].unit);
        const QString choice = units.value(ids[unknownIndex]).toString();
        const double factor = factorOf(unit, choice);
        const QString shownUnit = chosenSymbol(unit, choice);
        const QString symbol = symbolOf(unknownIndex);

        // The working: the formula turned round for the unknown when it
        // appears once, checked against the answer, else solved by search.
        steps << step(tr(N("Formula")), QString::fromUtf8(calculator->formula));
        const Expression::Term leftTerm = Expression::compile(equation.left(equals), ids, false).term();
        const Expression::Term rightTerm = Expression::compile(equation.mid(equals + 1), ids, false).term();
        Expression::Term solved;
        std::vector<double> check = values;
        check[unknownIndex] = root;
        const bool rearranged = std::isfinite(root)
            && FormulaSteps::isolate(leftTerm, rightTerm, unknownIndex, &solved)
            && std::fabs(FormulaSteps::evaluate(solved, check) - root) <= 1e-6 * std::max(1e-300, std::fabs(root));
        // Nothing to turn round when the unknown already stands alone.
        const bool alone = (leftTerm.kind == Expression::Term::Variable && leftTerm.variable == unknownIndex)
            || (rightTerm.kind == Expression::Term::Variable && rightTerm.variable == unknownIndex);
        if (rearranged) {
            if (!alone)
                steps << step(tr(N("Rearranged for %1")).arg(symbol),
                              symbol + QStringLiteral(" = ") + FormulaSteps::print(solved, symbolOf));
            steps << step(tr(N("Put in the values")),
                          symbol + QStringLiteral(" = ") + FormulaSteps::print(solved, valueOf));
        } else {
            steps << step(tr(N("Put in the values")),
                          FormulaSteps::print(leftTerm, valueOf) + QStringLiteral(" = ")
                              + FormulaSteps::print(rightTerm, valueOf));
        }
        if (!std::isfinite(root)) {
            result.insert(QStringLiteral("steps"), steps);
            result.insert(QStringLiteral("error"), tr(N("No solution for these values")));
            return result;
        }
        values[unknownIndex] = root;
        numbers.insert(ids[unknownIndex], root);
        steps << step(rearranged ? tr(N("Answer")) : tr(N("Solved numerically")),
                      symbol + QStringLiteral(" = ") + withUnit(formatScience(root), unit)
                          + (factor != 1 ? QStringLiteral(" = ") + withUnit(formatScience(root / factor), shownUnit)
                                         : QString()));
        result.insert(QStringLiteral("numbers"), numbers);
        result.insert(QStringLiteral("value"), root / factor);
        result.insert(QStringLiteral("text"), formatScience(root / factor));
        result.insert(QStringLiteral("plain"), plainScience(root / factor));
        result.insert(QStringLiteral("unit"), shownUnit);
    }

    QVariantList outputs;
    // A shape stands or falls with its first measure: sides 1, 2 and 10
    // have a perimeter but no triangle.
    bool anyFinite = solvable;
    bool firstFinite = true;
    for (const Output &output : calculator->outputs) {
        const QString text = QString::fromLatin1(output.expression);
        const Expression expression = Expression::compile(text, ids, true);
        const double value = expression.isValid() ? expression.evaluate(values.data()) : notANumber;
        anyFinite = anyFinite || std::isfinite(value);
        if (outputs.isEmpty())
            firstFinite = std::isfinite(value);
        // Its working on one line: V = π·r²·h = π·1.5²·4 = 28.27.
        const Expression::Term term = Expression::compile(text, ids, false).term();
        const QString working = std::isfinite(value)
            ? QStringLiteral("%1 = %2 = %3 = %4").arg(QString::fromUtf8(output.symbol), FormulaSteps::print(term, symbolOf),
                                                     FormulaSteps::print(term, valueOf),
                                                     withUnit(formatScience(value), QString::fromUtf8(output.unit)))
            : QString();
        outputs << QVariantMap{{"symbol", QString::fromUtf8(output.symbol)}, {"name", tr(output.name)},
                               {"unit", QString::fromUtf8(output.unit)},
                               {"text", std::isfinite(value) ? formatScience(value) : QStringLiteral("—")},
                               {"plain", std::isfinite(value) ? plainScience(value) : QString()},
                               {"working", working}};
    }
    result.insert(QStringLiteral("outputs"), outputs);
    result.insert(QStringLiteral("steps"), steps);
    if (!anyFinite || (!solvable && !firstFinite)) {
        result.insert(QStringLiteral("error"),
                      id == QLatin1String("triangle") ? tr(N("These sides don't make a triangle"))
                                                      : tr(N("No solution for these values")));
        return result;
    }
    result.insert(QStringLiteral("ok"), true);
    return result;
}

QVariantList Sciences::scene(const QString &id, const QVariantMap &numbers, double phase,
                             const QString &accent) const {
    const Calculator *calculator = find(id);
    if (!calculator)
        return {};
    // Missing quantities fall back to the calculator's starting values, so
    // the picture stays put while a field is being retyped.
    QVariantMap values;
    for (const Var &var : calculator->variables) {
        const Expression expression = Expression::compile(QString::fromUtf8(var.text));
        values.insert(QString::fromLatin1(var.id), expression.evaluate());
    }
    for (auto it = numbers.begin(); it != numbers.end(); ++it)
        values.insert(it.key(), it.value());

    Scene scene(accent);
    phase = phase - std::floor(phase);
    if (QLatin1String(calculator->field) == QLatin1String("geometry"))
        geometryScene(scene, id, values);
    else if (QLatin1String(calculator->field) == QLatin1String("chemistry"))
        chemistryScene(scene, id, values, phase);
    else
        physicsScene(scene, id, values, phase);
    return scene.items;
}

QVariantMap Sciences::graph(const QString &id, const QVariantMap &numbers, const QString &unknown,
                            const QString &along) const {
    QVariantMap result{{"ok", false}};
    const Calculator *calculator = find(id);
    if (!calculator)
        return result;
    const QStringList ids = variableIds(*calculator);
    const int x = ids.indexOf(along);
    const bool solvable = QString::fromLatin1(calculator->equation).size() > 0;
    const int y = solvable ? ids.indexOf(unknown) : -1;
    if (x < 0 || x == y || (solvable && y < 0) || (!solvable && calculator->outputs.empty()))
        return result;

    std::vector<double> values(ids.size(), notANumber);
    for (int i = 0; i < ids.size(); ++i) {
        bool ok = false;
        const double value = numbers.value(ids[i]).toDouble(&ok);
        if (ok && std::isfinite(value))
            values[i] = value;
    }
    Expression::Term curve;
    QString yName;
    if (solvable) {
        const QString equation = QString::fromLatin1(calculator->equation);
        const int equals = equation.indexOf(QLatin1Char('='));
        const Expression::Term left = Expression::compile(equation.left(equals), ids, false).term();
        const Expression::Term right = Expression::compile(equation.mid(equals + 1), ids, false).term();
        if (!FormulaSteps::isolate(left, right, y, &curve)) {
            result.insert(QStringLiteral("error"), tr(N("This one can only be solved numerically, so it can't be plotted")));
            return result;
        }
        yName = QString::fromUtf8(calculator->variables[y].symbol);
    } else {
        curve = Expression::compile(QString::fromLatin1(calculator->outputs.front().expression), ids, false).term();
        yName = QString::fromUtf8(calculator->outputs.front().symbol);
    }
    for (int i = 0; i < ids.size(); ++i) {
        if (i != x && i != y && FormulaSteps::contains(curve, i) && !std::isfinite(values[i]))
            return result;
    }
    const QString function = FormulaSteps::printPlain(curve, [&](int i) {
        return i == x ? QStringLiteral("x") : plainScience(values[i]);
    });

    // From zero to twice the value now, so the point sits mid-plot; an
    // angle runs over its whole range.
    const double now = std::isfinite(values[x]) ? values[x] : 1;
    double from, to;
    if (calculator->variables[x].range == Range::Angle) {
        from = 0;
        to = 90;
    } else if (calculator->variables[x].range == Range::Positive || now > 0) {
        from = 0;
        to = now > 0 ? 2 * now : 1;
    } else {
        from = now - std::max(1.0, std::fabs(now));
        to = now + std::max(1.0, std::fabs(now));
    }
    if (calculator->variables[x].range == Range::Angle && now > 90)
        to = 180;
    std::vector<double> at = values;
    at[x] = now;
    const double yNow = FormulaSteps::evaluate(curve, at);
    result.insert(QStringLiteral("ok"), true);
    result.insert(QStringLiteral("function"), function);
    result.insert(QStringLiteral("from"), from);
    result.insert(QStringLiteral("to"), to);
    result.insert(QStringLiteral("x"), now);
    result.insert(QStringLiteral("y"), yNow);
    result.insert(QStringLiteral("xName"), QString::fromUtf8(calculator->variables[x].symbol));
    result.insert(QStringLiteral("yName"), yName);
    return result;
}

QVariantList Sciences::constants() const {
    struct Constant {
        const char *symbol;
        const char *name;
        const char *value;   // As typed into a field.
        const char *unit;
    };
    static const Constant list[] = {
        {"g", N("Standard gravity"), "9.80665", "m/s²"},
        {"c", N("Speed of light"), "299792458", "m/s"},
        {"G", N("Gravitational constant"), "6.6743*10^(-11)", "N·m²/kg²"},
        {"e", N("Elementary charge"), "1.602176634*10^(-19)", "C"},
        {"mₑ", N("Electron mass"), "9.1093837015*10^(-31)", "kg"},
        {"mₚ", N("Proton mass"), "1.67262192369*10^(-27)", "kg"},
        {"h", N("Planck constant"), "6.62607015*10^(-34)", "J·s"},
        {"k_B", N("Boltzmann constant"), "1.380649*10^(-23)", "J/K"},
        {"N_A", N("Avogadro constant"), "6.02214076*10^23", "1/mol"},
        {"R", N("Gas constant"), "8.314462618", "J/(mol·K)"},
        {"ε₀", N("Vacuum permittivity"), "8.8541878128*10^(-12)", "F/m"},
        {"μ₀", N("Vacuum permeability"), "1.25663706212*10^(-6)", "H/m"},
        {"k", N("Coulomb constant"), "8.9875517923*10^9", "N·m²/C²"},
        {"σ", N("Stefan–Boltzmann constant"), "5.670374419*10^(-8)", "W/(m²·K⁴)"},
        {"atm", N("Standard atmosphere"), "101325", "Pa"},
        {"c_s", N("Speed of sound in air (20 °C)"), "343", "m/s"},
        {"ρ_w", N("Density of water"), "1000", "kg/m³"},
        {"u", N("Atomic mass unit"), "1.66053906660*10^(-27)", "kg"},
    };
    QVariantList result;
    for (const Constant &constant : list) {
        const double value = Expression::compile(QString::fromLatin1(constant.value)).evaluate();
        result << QVariantMap{{"symbol", QString::fromUtf8(constant.symbol)}, {"name", tr(constant.name)},
                              {"value", QString::fromLatin1(constant.value)}, {"text", formatScience(value)},
                              {"unit", QString::fromUtf8(constant.unit)}};
    }
    return result;
}

void Sciences::copyText(const QString &text) const {
    if (QClipboard *clipboard = QGuiApplication::clipboard())
        clipboard->setText(text);
}

QString Sciences::formatScience(double value) {
    if (std::isnan(value))
        return QStringLiteral("—");
    if (std::isinf(value))
        return value > 0 ? QStringLiteral("∞") : QStringLiteral("−∞");
    const double size = std::fabs(value);
    if (size < 1e-300)
        return QStringLiteral("0");
    QString text;
    if (size >= 1e-4 && size < 1e12) {
        // Eight significant digits, without trailing zeros.
        const int decimals = std::clamp(7 - int(std::floor(std::log10(size))), 0, 12);
        text = QString::number(value, 'f', decimals);
        if (text.contains(QLatin1Char('.'))) {
            while (text.endsWith(QLatin1Char('0')))
                text.chop(1);
            if (text.endsWith(QLatin1Char('.')))
                text.chop(1);
        }
        text = Backend::groupDigits(text);
    } else {
        int exponent = int(std::floor(std::log10(size)));
        double mantissa = value / std::pow(10.0, exponent);
        if (std::fabs(mantissa) >= 9.9999995) {
            mantissa /= 10;
            ++exponent;
        }
        QString digits = QString::number(mantissa, 'f', 6);
        while (digits.endsWith(QLatin1Char('0')))
            digits.chop(1);
        if (digits.endsWith(QLatin1Char('.')))
            digits.chop(1);
        static const QString superscripts = QStringLiteral("⁰¹²³⁴⁵⁶⁷⁸⁹");
        QString power;
        for (const QChar c : QString::number(std::abs(exponent)))
            power += superscripts.at(c.digitValue());
        text = digits + QStringLiteral(" × 10") + (exponent < 0 ? QStringLiteral("⁻") : QString()) + power;
    }
    text.replace(QLatin1Char('-'), QStringLiteral("−"));
    return text;
}

QString Sciences::plainScience(double value) {
    if (!std::isfinite(value))
        return QString();
    const double size = std::fabs(value);
    if (size == 0 || (size >= 1e-4 && size < 1e12)) {
        QString text = QString::number(value, 'f', std::clamp(11 - int(std::floor(std::log10(std::max(size, 1e-300)))), 0, 15));
        if (text.contains(QLatin1Char('.'))) {
            while (text.endsWith(QLatin1Char('0')))
                text.chop(1);
            if (text.endsWith(QLatin1Char('.')))
                text.chop(1);
        }
        return text;
    }
    const int exponent = int(std::floor(std::log10(size)));
    QString mantissa = QString::number(value / std::pow(10.0, exponent), 'f', 10);
    while (mantissa.endsWith(QLatin1Char('0')))
        mantissa.chop(1);
    if (mantissa.endsWith(QLatin1Char('.')))
        mantissa.chop(1);
    return QStringLiteral("%1*10^(%2)").arg(mantissa).arg(exponent);
}

QStringList Sciences::resistorBands(double ohms) {
    static const char *digits[] = {"black", "brown", "red", "orange", "yellow", "green", "blue", "violet",
                                   "grey", "white"};
    // The code covers 0.10 Ω (brown, black, silver) to 99 GΩ (white, white, white).
    if (!(ohms > 0) || !std::isfinite(ohms))
        ohms = 0.1;
    ohms = std::clamp(ohms, 0.1, 99e9);
    int exponent = int(std::floor(std::log10(ohms)));
    long long two = std::llround(ohms / std::pow(10.0, exponent - 1));
    if (two >= 100) {
        two /= 10;
        ++exponent;
    }
    const int power = std::clamp(exponent - 1, -2, 9);
    const QString multiplier = power == -1 ? QStringLiteral("gold")
        : power == -2 ? QStringLiteral("silver") : QString::fromLatin1(digits[power]);
    return {QString::fromLatin1(digits[two / 10]), QString::fromLatin1(digits[two % 10]), multiplier,
            QStringLiteral("gold")};
}
