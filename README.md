# Omacalc

A dead-simple calculator built with Qt Quick and C++ that automatically follows the Omarchy theme and system dark/light mode.

<img width="800" alt="Omacalc with the Tokyo Night theme" src="screenshots/omacalc.png" />


## Install

Install via the Omarchy Package Repository via the `omacalc` package.

## Usage

The keypad covers the basics: the four arithmetic operators with the usual
precedence (`×` and `÷` before `+` and `−`), decimals, percent, sign toggle,
and backspace. The expression builds up above the display and stays visible
with the result after `=`, so `42 × 3 + 7` reads back exactly as it was entered.
From the keyboard, `^` raises to a power ahead of everything else, so
`2 × 3 ^ 2` gives `18`.

Numbers are grouped with thousands separators as you type, in the display and
the expression line alike, so `1234567.89` reads as `1,234,567.89`. The
fraction is left ungrouped.

Percent follows the familiar calculator convention: with a pending `+` or `−`
it takes that percentage of the running total (`200 + 10 % =` gives `220`),
while with `×`, `÷`, or `^` — or on its own — it simply divides by 100.

Everything works from the keyboard too:

- `0-9`, `.`, `+`, `-`, `*` or `x`, `/`, `^`, and `%` enter digits and operators.
  The numpad enters digits whether or not NumLock is on.
- `Enter` or `=` calculates.
- `Backspace` deletes the last digit.
- `C` or `Escape` clears.
- `S` toggles the sign.
- `Ctrl+C` or `Super+C` copies the result, without separators.
- `Ctrl+V` or `Super+V` pastes a number, with or without separators.

## Modes

The tabs along the top switch modes, as do `Ctrl+1` to `Ctrl+9`, `Ctrl+0`
(Chemistry) and `Ctrl+Tab`. When the window is too narrow for every tab, they fold into
one menu button. The window widens for the plotting and 3D modes.

- **Standard** — the keypad calculator described above.
- **Scientific** — type or tap a whole expression and see its value as you
  type: `2sin(30) + √16`, `5!`, `log(8, 2)`, `root(27, 3)`. `DEG`/`RAD`
  switches the angle unit. `Enter` keeps the line in the history and stores
  the value as `ans`. Starting the next line with an operator continues from
  it. `Up` recalls the last line, and clicking a history line edits it again.
  A line like `r = 5` stores a variable, so `π r^2` works on the next line;
  stored variables show as chips that type their name when clicked. The
  history, variables, `ans` and the angle unit are kept between launches.
- **Graphing** — up to six curves `y = f(x)` in different colors. Drag to pan,
  scroll or pinch to zoom around the pointer, and double-click to reset. Hover
  to read each curve's value at the pointer. Asymptotes, as in `tan(x)` or
  `1/x`, are left open instead of joined.
- **Integral** — the definite integral `∫ f(x) dx` from `a` to `b`, computed
  with adaptive Gauss–Kronrod quadrature as you type and shaded on the plot.
  Limits may be expressions (`pi/2`) or `inf`/`-inf` for improper integrals,
  so `e^(-x^2)` from `-inf` to `inf` gives √π ≈ `1.7724538509`.
- **Solver** — the roots of `f(x)`, or of an equation such as `cos x = x`, in
  a range, with its minima and maxima, all marked on the plot. Below them,
  `f(a)`, `f′(a)` and `f″(a)` at a point, with the tangent drawn dashed.
  Clicking a root or turning point takes the derivative there.
- **Units** — one value in every unit of a kind at once: length, mass,
  temperature, area, volume, speed, time, data, energy, power, pressure and
  angle. The value may be an expression. Clicking a row copies its number,
  and `⇄` switches to typing in that unit. Works offline.
- **Programmer** — whole numbers of 8, 16, 32 or 64 bits, signed or
  unsigned, shown in hex, decimal, octal and binary together; click a base
  to type in it. Operators follow C: `& | ^ ~ << >>` (or `and or xor not shl
  shr`), `+ − × ÷ %` and `**`, wrapping at the width as a register does.
  `0x`, `0b` and `0o` prefixes pick a base. Each bit can be clicked to flip
  it, and `Ctrl+C` copies the value in the current base.
- **Geometry** — plane figures (square, rectangle, triangle from three
  sides, circle, ellipse, trapezoid, parallelogram, rhombus, regular
  polygon), solids (cube, cuboid, sphere, hemisphere, cylinder, cone,
  frustum, square pyramid, tetrahedron, triangular prism, torus), the
  Pythagorean theorem and the distance between two points in space. Type the
  dimensions to read area, perimeter, volume, surface area, diagonals and
  angles, each drawn in 3D.
- **Physics** — 81 formulas in motion, forces, energy and momentum,
  rotation and oscillation, fluids, optics, materials, electricity,
  magnetism, electromagnetic induction, heat and thermodynamics, waves and
  sound, nuclear physics, and relativity, light and sound: from `F = m·a`
  and Ohm's law to Bernoulli, Faraday's law, the Doppler effect and
  radioactive decay. Each one solves for whichever quantity is marked ◉,
  from the others, and shows a 3D scene, many of them moving: a pendulum
  swinging, electrons running round a circuit with resistors in the real
  colour code, a magnet sliding into a coil, gas molecules under a piston.
- **Chemistry** — three sections:
  - *Reactions*: the molar mass and composition of a formula (`H2SO4`,
    `Ca(OH)2`, `CuSO4·5H2O`, `SO4^2-`), reactions balanced with the smallest
    whole coefficients (`Fe + O2 = Fe2O3` gives `4Fe + 3O₂ → 2Fe₂O₃`, with
    charges kept in balance too), and, given the grams of one or more
    reactants, which runs out first, how much of each product forms and
    what is left over. Each substance is a 3D ball-and-stick molecule
    shaped as VSEPR predicts: about seventy common ones from their known
    structure, the rest from a guess at the bonds.
  - *Solutions*: moles from mass, molar concentration, dilution, mass
    percentage, pH and pOH, and gas volume, worked like the Physics
    formulas. A molar mass can be typed as a formula: `NaCl`.
  - *Periodic table*: all 118 elements by kind; one picked shows its mass,
    place, electron configuration (`[Ar] 3d⁶ 4s²`, with exceptions such
    as copper's `[Ar] 3d¹⁰ 4s¹`) and a moving Bohr model.

- **Graphs** — draw a graph of nodes and edges: click to add a node, drag
  to move it, connect two with *Connect*, double-click a weight to change
  it, and remove with *Delete*; edges can be directed and weighted. Then run
  breadth- or depth-first search, shortest paths (Dijkstra, Bellman–Ford,
  which also finds negative cycles), minimum spanning trees (Prim,
  Kruskal), topological sort, connected (or strongly connected) components,
  graph colouring or cycle finding, and play it back step by step — each
  step says what the algorithm does and colours the nodes and edges it
  touches. Examples to start from include a map of cities and a task plan.

In Geometry, Physics and Chemistry's formulas:

- **Show steps** gives the working, as a textbook would: the formula
  rearranged for the unknown, `a = (F₁ − F₂) / m`, the numbers put in, and
  the answer; a shape shows each measure as `V = π·r²·h = π·1.5²·4 = 28.27`.
  A formula with the unknown in two places, as `s = v₀t + ½at²` for t, says
  it was solved numerically.
- Each value has a **unit** beside it (km/h, g, mA, kΩ, bar…), converted to
  SI for the working and back for the answer.
- **Graph** plots the answer against any other quantity in the formula, the
  rest held where they are, with the current point marked.
- **Constants** puts g, c, G, e, Nₐ, k_B, R, ε₀, μ₀ and others into the field
  typed in last.

In Geometry and Physics, `‹` and `›` (or `Alt+↑` and `Alt+↓`) step through
the calculators, and the name between them (or `Ctrl+F`) opens a list to
search, in English or the interface language, or to browse by group; `↑`,
`↓` and `Enter` pick from it. The last few calculators used sit underneath
as chips.

The 3D views turn slowly by themselves; drag to turn them, scroll to zoom
and double-click to reset.

Expressions accept `+ − × ÷ ^ !`, parentheses, `|x|`, implicit multiplication
(`2x`, `3(x+1)`, `xsinx`), `π`/`pi`, `e`, and the functions `sin cos tan cot
sec csc asin acos atan sinh cosh tanh asinh acosh atanh sqrt cbrt abs ln log
lg log2 exp floor ceil round sign gamma root mod min max`. `sin^2 x` means
`(sin x)^2`, and `sin 2x` means `sin(2x)`.

The interface follows the language picked in Omarchy. The 🌐 button at the
top right picks another of Omarchy's languages for the calculator alone,
kept between launches, or goes back to following Omarchy; the menu shows
how much of a language is translated, the rest showing in English.

Colors follow the current Omarchy theme (`~/.local/state/omarchy/current/theme/colors.toml`)
and re-tint live when the theme changes. Text follows the desktop text size —
`omarchy display text size`, or GNOME's `text-scaling-factor`.

## Requirements

- Qt 6: `qt6-base`, `qt6-declarative`
- `xdg-desktop-portal` and a portal backend

The iA Writer Mono font is bundled under the SIL Open Font License 1.1; see
`fonts/OFL.txt`. The font is copyright Information Architects Inc. and based on
IBM Plex, copyright IBM Corp.

## Development

`bin/build` compiles `build/omacalc` with CMake, and `bin/test` builds and runs the tests offscreen. Building needs `cmake`, `make`, and a C++ compiler on top of the Qt packages above. The package itself is built in [omarchy-pkgs](https://github.com/omacom/omarchy-pkgs/tree/master/pkgbuilds/omacalc).
