#include <QtTest>
#include <QSignalSpy>
#include <QClipboard>
#include <QElapsedTimer>
#include <QGuiApplication>
#include <QJsonDocument>
#include <QJsonObject>
#include <QRect>
#include <QSettings>
#include <QVariant>
#include <QSet>
#include <QVector3D>
#include <cmath>
#include <limits>

#include "antiderivative.h"
#include "backend.h"
#include "chemistry.h"
#include "expression.h"
#include "graphtheory.h"
#include "mathtools.h"
#include "programmer.h"
#include "sceneview.h"
#include "sciences.h"
#include "solver.h"
#include "systemtheme.h"
#include "translator.h"
#include "units.h"

namespace {
void press(Backend &calculator, const QString &keys) {
    const QStringList sequence = keys.split(QLatin1Char(' '), Qt::SkipEmptyParts);
    for (const QString &key : sequence)
        calculator.pressKey(key);
}
}

class OmacalcTest : public QObject {
    Q_OBJECT

private slots:
    void initTestCase() {
        QVERIFY(m_settingsDirectory.isValid());
        QSettings::setDefaultFormat(QSettings::IniFormat);
        QSettings::setPath(QSettings::IniFormat, QSettings::UserScope,
                           m_settingsDirectory.path());
    }

    void startsAtZero() {
        Backend calculator;
        QCOMPARE(calculator.display(), QStringLiteral("0"));
        QCOMPARE(calculator.expression(), QString());
    }

    void calculatesPowers() {
        Backend calculator;
        press(calculator, "2 ^ 2 =");
        QCOMPARE(calculator.display(), QStringLiteral("4"));

        press(calculator, "clear 2 × 3 ^ 2 =");
        QCOMPARE(calculator.display(), QStringLiteral("18"));

        press(calculator, "clear 2 ^ 3 × 2 =");
        QCOMPARE(calculator.display(), QStringLiteral("16"));

        press(calculator, "clear 2 ^ 3 ^ 2 =");
        QCOMPARE(calculator.display(), QStringLiteral("512"));

        press(calculator, "clear 2 ^ 0 =");
        QCOMPARE(calculator.display(), QStringLiteral("1"));

        press(calculator, "clear 2 ^ 3 = ^ 2 =");
        QCOMPARE(calculator.display(), QStringLiteral("64"));

        press(calculator, "clear 2 sign ^ 3 =");
        QCOMPARE(calculator.display(), QStringLiteral("-8"));

        press(calculator, "clear 0 ^ 0 =");
        QCOMPARE(calculator.display(), QStringLiteral("1"));

        press(calculator, "clear 0 ^ 1 sign =");
        QCOMPARE(calculator.display(), QStringLiteral("Error"));

        press(calculator, "clear 2 sign ^ 0 . 5 =");
        QCOMPARE(calculator.display(), QStringLiteral("Error"));
        press(calculator, "5");
        QCOMPARE(calculator.display(), QStringLiteral("5"));
    }

    void calculatesWithPrecedence() {
        Backend calculator;
        press(calculator, "4 2 × 3 + 7 =");
        QCOMPARE(calculator.display(), QStringLiteral("133"));
        QCOMPARE(calculator.expression(), QStringLiteral("42 × 3 + 7"));

        press(calculator, "clear 2 + 3 × 4 =");
        QCOMPARE(calculator.display(), QStringLiteral("14"));

        press(calculator, "clear 1 0 - 4 ÷ 2 =");
        QCOMPARE(calculator.display(), QStringLiteral("8"));
    }

    void showsEntryWhileTyping() {
        Backend calculator;
        press(calculator, "4 2 ×");
        QCOMPARE(calculator.display(), QStringLiteral("42"));
        QCOMPARE(calculator.expression(), QStringLiteral("42 ×"));

        press(calculator, "3");
        QCOMPARE(calculator.display(), QStringLiteral("3"));
    }

    void handlesDecimals() {
        Backend calculator;
        press(calculator, ". 5 + . 2 5 =");
        QCOMPARE(calculator.display(), QStringLiteral("0.75"));

        // Binary-float noise stays out of the display.
        press(calculator, "clear 0 . 1 + 0 . 2 =");
        QCOMPARE(calculator.display(), QStringLiteral("0.3"));

        // A second decimal point in one number is ignored.
        press(calculator, "clear 1 . 5 . 5");
        QCOMPARE(calculator.display(), QStringLiteral("1.55"));
    }

    void divisionByZeroErrors() {
        Backend calculator;
        press(calculator, "1 ÷ 0 =");
        QCOMPARE(calculator.display(), QStringLiteral("Error"));

        // Digits recover from an error without an explicit clear.
        press(calculator, "5");
        QCOMPARE(calculator.display(), QStringLiteral("5"));
    }

    void percentOfRunningTotal() {
        Backend calculator;

        // With a pending + or −, x% means x percent of the running total.
        press(calculator, "2 0 0 + 1 0 % =");
        QCOMPARE(calculator.display(), QStringLiteral("220"));

        press(calculator, "clear 2 0 0 - 1 0 % =");
        QCOMPARE(calculator.display(), QStringLiteral("180"));

        // With ×, ÷, or ^, or standalone, x% is simply x ÷ 100.
        press(calculator, "clear 2 0 0 × 1 0 % =");
        QCOMPARE(calculator.display(), QStringLiteral("20"));

        press(calculator, "clear 2 ^ 1 0 % =");
        QCOMPARE(calculator.display(), Backend::formatNumber(std::pow(2.0, 0.1)));

        press(calculator, "clear 5 0 %");
        QCOMPARE(calculator.display(), QStringLiteral("0.5"));

        // After equals, percent picks up from the result.
        press(calculator, "clear 4 0 + 1 0 = %");
        QCOMPARE(calculator.display(), QStringLiteral("0.5"));
    }

    void percentAndSign() {
        Backend calculator;
        press(calculator, "8 sign");
        QCOMPARE(calculator.display(), QStringLiteral("-8"));
        press(calculator, "sign");
        QCOMPARE(calculator.display(), QStringLiteral("8"));

        press(calculator, "clear 4 + 8 sign =");
        QCOMPARE(calculator.display(), QStringLiteral("-4"));
    }

    void signStartsNewOperand() {
        Backend calculator;

        // Sign with nothing typed starts a fresh negative operand rather than
        // negating the previous one: 4 + ± 2 = is 4 + (-2), not 4 + (-42).
        press(calculator, "4 + sign 2 =");
        QCOMPARE(calculator.display(), QStringLiteral("2"));
        QCOMPARE(calculator.expression(), QStringLiteral("4 + -2"));

        press(calculator, "clear sign");
        QCOMPARE(calculator.display(), QStringLiteral("-0"));
        press(calculator, "5");
        QCOMPARE(calculator.display(), QStringLiteral("-5"));
    }

    void chainsWithFullPrecision() {
        Backend calculator;

        // Chaining continues from the exact value, not the rounded display.
        press(calculator, "1 ÷ 3 = × 3 =");
        QCOMPARE(calculator.display(), QStringLiteral("1"));

        // Integers within the 15-digit entry limit survive exactly.
        press(calculator, "clear 9 9 9 9 9 9 9 9 9 9 9 9 9 9 =");
        QCOMPARE(calculator.display(), QStringLiteral("99,999,999,999,999"));
    }

    void capsEntryAtFifteenDigits() {
        Backend calculator;
        press(calculator, "1 2 3 4 5 6 7 8 9 1 2 3 4 5 6 7 8");
        QCOMPARE(calculator.display(), QStringLiteral("123,456,789,123,456"));

        // The decimal point does not count against the digit cap.
        press(calculator, "clear . 1 2 3 4 5 6 7 8 9 1 2 3 4 5 6 7");
        QCOMPARE(calculator.display(), QStringLiteral("0.123456789123456"));
    }

    void backspaceEdits() {
        Backend calculator;
        press(calculator, "1 2 3 backspace");
        QCOMPARE(calculator.display(), QStringLiteral("12"));

        press(calculator, "backspace backspace backspace");
        QCOMPARE(calculator.display(), QStringLiteral("0"));
    }

    void treatsExponentFormAsAWholeValue() {
        Backend calculator;

        // A digit after a tiny percent starts a new number rather than
        // extending the exponent of 1e-05 into 1e-055.
        press(calculator, ". 0 0 1 % 5");
        QCOMPARE(calculator.display(), QStringLiteral("5"));

        press(calculator, "clear . 0 0 1 % .");
        QCOMPARE(calculator.display(), QStringLiteral("0."));

        // Backspace on 1e+15 clears it rather than leaving 1e+1, which is 10.
        press(calculator, "clear 1 0 0 0 0 0 0 0 0 0 0 0 0 0 0 × 1 0 = backspace");
        QCOMPARE(calculator.display(), QStringLiteral("0"));

        press(calculator, "clear . 0 0 1 % sign × 2 =");
        QCOMPARE(calculator.display(), QStringLiteral("-2e-05"));

        // A fresh number replaces only the operand, not the pending sum, and
        // a decimal point starts one too rather than landing after 1e-05.
        press(calculator, "clear 2 + . 0 0 1 % 5 =");
        QCOMPARE(calculator.display(), QStringLiteral("7"));
        press(calculator, "clear 2 + . 0 0 1 % . 5 =");
        QCOMPARE(calculator.display(), QStringLiteral("2.5"));

        // Backspace leaves a zero operand, not the 2 before it.
        press(calculator, "clear 2 + . 0 0 1 % backspace");
        QCOMPARE(calculator.display(), QStringLiteral("0"));
        QCOMPARE(calculator.expression(), QStringLiteral("2 +"));
    }

    void percentOfAHugeTotal() {
        Backend calculator;

        // 1e308 is near the largest double; taking 100 % of it must not
        // overflow on the way there.
        press(calculator, "1 0 ^ 3 0 8 = - 1 0 0 % =");
        QCOMPARE(calculator.display(), QStringLiteral("0"));

        // A percentage beyond any double is an error, not an "inf" entry.
        press(calculator, "clear 1 0 ^ 3 0 8 = + 1 0 0 0 %");
        QCOMPARE(calculator.display(), QStringLiteral("Error"));
        QCOMPARE(calculator.expression(), QStringLiteral("1e+308 + 1,000 %"));
    }

    void chainsFromResult() {
        Backend calculator;
        press(calculator, "6 × 7 = × 2 =");
        QCOMPARE(calculator.display(), QStringLiteral("84"));
        QCOMPARE(calculator.expression(), QStringLiteral("42 × 2"));

        // A digit after equals starts fresh instead of appending to the result.
        press(calculator, "9");
        QCOMPARE(calculator.display(), QStringLiteral("9"));
        QCOMPARE(calculator.expression(), QString());
    }

    void replacesDanglingOperator() {
        Backend calculator;
        press(calculator, "4 + × 2 =");
        QCOMPARE(calculator.display(), QStringLiteral("8"));

        // Equals with a trailing operator drops it.
        press(calculator, "clear 9 + =");
        QCOMPARE(calculator.display(), QStringLiteral("9"));
    }

    void pastesNumbers() {
        Backend calculator;
        QClipboard *clipboard = QGuiApplication::clipboard();

        clipboard->setText(QStringLiteral(" 42.5 "));
        calculator.pasteNumber();
        QCOMPARE(calculator.display(), QStringLiteral("42.5"));

        // A pasted number is a normal entry that calculates like any other.
        press(calculator, "+ . 5 =");
        QCOMPARE(calculator.display(), QStringLiteral("43"));

        // Decimal commas are welcome; garbage is ignored.
        clipboard->setText(QStringLiteral("1,5"));
        calculator.pasteNumber();
        QCOMPARE(calculator.display(), QStringLiteral("1.5"));

        clipboard->setText(QStringLiteral("not a number"));
        calculator.pasteNumber();
        QCOMPARE(calculator.display(), QStringLiteral("1.5"));

        // Thousands separators, as the display shows them, paste back in.
        clipboard->setText(QStringLiteral("1,234,567.89"));
        calculator.pasteNumber();
        QCOMPARE(calculator.display(), QStringLiteral("1,234,567.89"));

        clipboard->setText(QStringLiteral("−12,000"));
        calculator.pasteNumber();
        QCOMPARE(calculator.display(), QStringLiteral("-12,000"));
    }

    void groupsThousands() {
        Backend calculator;
        press(calculator, "1 2 3 4");
        QCOMPARE(calculator.display(), QStringLiteral("1,234"));

        // The fraction is not grouped, and a trailing point stays visible.
        press(calculator, ". 5 6 7 8");
        QCOMPARE(calculator.display(), QStringLiteral("1,234.5678"));

        press(calculator, "× 1 0 0 0 =");
        QCOMPARE(calculator.display(), QStringLiteral("1,234,567.8"));
        QCOMPARE(calculator.expression(), QStringLiteral("1,234.5678 × 1,000"));

        // Chaining and editing after a result work from the plain value.
        press(calculator, "+ 1 =");
        QCOMPARE(calculator.display(), QStringLiteral("1,234,568.8"));
        press(calculator, "backspace backspace");
        QCOMPARE(calculator.display(), QStringLiteral("1,234,568"));

        press(calculator, "clear 1 0 0 0 0 0 0 sign");
        QCOMPARE(calculator.display(), QStringLiteral("-1,000,000"));
    }

    void copiesWithoutSeparators() {
        Backend calculator;
        press(calculator, "1 2 3 4 5 6 7 . 5");
        calculator.copyResult();
        QCOMPARE(QGuiApplication::clipboard()->text(), QStringLiteral("1234567.5"));
    }

    void groupsDigits() {
        QCOMPARE(Backend::groupDigits(QStringLiteral("0")), QStringLiteral("0"));
        QCOMPARE(Backend::groupDigits(QStringLiteral("999")), QStringLiteral("999"));
        QCOMPARE(Backend::groupDigits(QStringLiteral("1000")), QStringLiteral("1,000"));
        QCOMPARE(Backend::groupDigits(QStringLiteral("-100000")), QStringLiteral("-100,000"));
        QCOMPARE(Backend::groupDigits(QStringLiteral("0.123456")), QStringLiteral("0.123456"));
        QCOMPARE(Backend::groupDigits(QStringLiteral("1.5e+20")), QStringLiteral("1.5e+20"));
        QCOMPARE(Backend::groupDigits(QStringLiteral("Error")), QStringLiteral("Error"));
    }

    void evaluatesTokens() {
        bool ok = false;
        QCOMPARE(Backend::evaluateTokens({"2", "+", "3", "×", "4"}, &ok), 14.0);
        QVERIFY(ok);

        QCOMPARE(Backend::evaluateTokens({"2", "^", "3"}, &ok), 8.0);
        QVERIFY(ok);

        QCOMPARE(Backend::evaluateTokens({"2", "^", "3", "^", "2"}, &ok), 512.0);
        QVERIFY(ok);

        Backend::evaluateTokens({"2", "+"}, &ok);
        QVERIFY(!ok);

        Backend::evaluateTokens({"1", "÷", "0"}, &ok);
        QVERIFY(!ok);
    }

    void opensAtTheDesignSizeForTheTextScale() {
        Backend calculator;
        calculator.setTextScale(1);
        QVariantMap size = calculator.defaultWindowSize();
        QCOMPARE(size.value(QStringLiteral("width")).toInt(), 400);
        QCOMPARE(size.value(QStringLiteral("height")).toInt(), 568);

        calculator.setTextScale(1.5);
        size = calculator.defaultWindowSize();
        QCOMPARE(size.value(QStringLiteral("width")).toInt(), 600);
        QCOMPARE(size.value(QStringLiteral("height")).toInt(), 852);

        // Below the design size the window stays at Main.qml's minimum.
        calculator.setTextScale(0.5);
        size = calculator.defaultWindowSize();
        QCOMPARE(size.value(QStringLiteral("width")).toInt(), 300);
        QCOMPARE(size.value(QStringLiteral("height")).toInt(), 430);

        calculator.setTextScale(qQNaN());
        size = calculator.defaultWindowSize();
        QCOMPARE(size.value(QStringLiteral("width")).toInt(), 400);
        QCOMPARE(size.value(QStringLiteral("height")).toInt(), 568);
    }

    void dropsASavedWindowRectangle() {
        QSettings written;
        written.setValue(QStringLiteral("window/geometry"), QRect(0, 0, 1896, 1030));
        written.setValue(QStringLiteral("window/maximized"), true);
        written.setValue(QStringLiteral("unrelated"), QStringLiteral("kept"));
        written.sync();

        Backend calculator;
        Q_UNUSED(calculator);

        QSettings stored;
        QVERIFY(!stored.contains(QStringLiteral("window/geometry")));
        QVERIFY(!stored.contains(QStringLiteral("window/maximized")));
        QCOMPARE(stored.value(QStringLiteral("unrelated")).toString(), QStringLiteral("kept"));
    }

    void normalizesThePortalTextScale() {
        bool known = false;
        QCOMPARE(SystemTheme::normalizedTextScale(QVariant(1.25), &known), 1.25);
        QVERIFY(known);

        known = false;
        QCOMPARE(SystemTheme::normalizedTextScale(QVariant(4.0), &known), 3.0);
        QVERIFY(known);

        known = false;
        QCOMPARE(SystemTheme::normalizedTextScale(QVariant(0.1), &known), 0.5);
        QVERIFY(known);

        known = false;
        QCOMPARE(SystemTheme::normalizedTextScale(QVariant(0.0), &known), 1.0);
        QVERIFY(!known);

        known = false;
        QCOMPARE(SystemTheme::normalizedTextScale(QVariant(QStringLiteral("nope")), &known), 1.0);
        QVERIFY(!known);
    }

    void readsThePortalTextScaleWithoutStalling() {
        QElapsedTimer timer;
        timer.start();
        SystemTheme theme;
        QVERIFY(timer.elapsed() < 2000);
        QVERIFY(theme.textScale() >= 0.5);
        QVERIFY(theme.textScale() <= 3.0);
    }

    void everyCatalogParses() {
        // A broken catalog loads as nothing, which shows English rather than failing.
        const QString catalogs = QFINDTESTDATA("../src/i18n");
        QVERIFY(!catalogs.isEmpty());
        const QStringList files = QDir(catalogs).entryList({QStringLiteral("*.json")});
        QVERIFY(!files.isEmpty());
        for (const QString &name : files) {
            QFile file(catalogs + QLatin1Char('/') + name);
            QVERIFY(file.open(QIODevice::ReadOnly));
            QJsonParseError error;
            const QJsonDocument catalog = QJsonDocument::fromJson(file.readAll(), &error);
            QVERIFY2(error.error == QJsonParseError::NoError && catalog.isObject(),
                     qPrintable(name + QStringLiteral(": ") + error.errorString()));
            for (const QJsonValue &value : catalog.object())
                QVERIFY2(value.isString() && !value.toString().isEmpty(), qPrintable(name));
        }
    }

    // A language picked in the app wins over Omarchy's until it is cleared,
    // and is kept for the next launch.
    void picksALanguageForTheApp() {
        QTemporaryDir directory;
        QFile language(directory.filePath(QStringLiteral("language")));
        QVERIFY(language.open(QIODevice::WriteOnly));
        language.write("ru\n");
        language.close();

        Translator translator(language.fileName(), QFINDTESTDATA("../src/i18n"));
        QCOMPARE(translator.language(), QStringLiteral("ru"));
        QCOMPARE(translator.translate("", "Physics"), QStringLiteral("Физика"));

        QSignalSpy changed(&translator, &Translator::changed);
        translator.choose("es-MX");
        QCOMPARE(translator.language(), QStringLiteral("es-MX"));
        QCOMPARE(translator.override(), QStringLiteral("es-MX"));
        QCOMPARE(translator.omarchyLanguage(), QStringLiteral("ru"));
        QVERIFY(changed.count() >= 1);
        QCOMPARE(Translator::savedOverride(), QStringLiteral("es-MX"));

        translator.choose("nonsense!");
        QCOMPARE(translator.language(), QStringLiteral("ru"));
        translator.choose("");
        QCOMPARE(translator.language(), QStringLiteral("ru"));
        QCOMPARE(Translator::savedOverride(), QString());

        // Every language offered has a catalog, English included.
        const QVariantList languages = translator.languages();
        QVERIFY(languages.size() >= 40);
        QStringList codes;
        for (const QVariant &entry : languages)
            codes << entry.toMap().value("code").toString();
        QVERIFY(codes.contains("en"));
        QVERIFY(codes.contains("ru"));
        for (const QString &code : codes)
            QVERIFY2(code == "en" || QFile::exists(QFINDTESTDATA("../src/i18n") + "/" + code + ".json"), qPrintable(code));
        QGuiApplication::setLayoutDirection(Qt::LeftToRight);
        QLocale::setDefault(QLocale::c());
    }

    void showsErrorInTheOmarchyLanguage() {
        QTemporaryDir directory;
        QFile language(directory.filePath(QStringLiteral("language")));
        QVERIFY(language.open(QIODevice::WriteOnly));
        language.write("da\n");
        language.close();

        Translator translator(language.fileName(), QFINDTESTDATA("../src/i18n"));
        QCoreApplication::installTranslator(&translator);
        Backend calculator;
        press(calculator, "1 ÷ 0 =");
        const QString display = calculator.display();
        QCoreApplication::removeTranslator(&translator);
        QGuiApplication::setLayoutDirection(Qt::LeftToRight);
        QLocale::setDefault(QLocale::c());

        QCOMPARE(display, QStringLiteral("Fejl"));
    }

    void evaluatesExpressions() {
        const auto value = [](const QString &text, bool degrees = false) {
            const Expression expression = Expression::compile(text, {QStringLiteral("x")}, degrees);
            if (!expression.isValid())
                qWarning() << text << expression.error();
            return expression.evaluate(2.0);
        };
        QCOMPARE(value("1 + 2 * 3"), 7.0);
        QCOMPARE(value("2^3^2"), 512.0);
        QCOMPARE(value("-2^2"), -4.0);
        QCOMPARE(value("2x"), 4.0);
        QCOMPARE(value("3(x + 1)"), 9.0);
        QCOMPARE(value("(x + 1)(x - 1)"), 3.0);
        QCOMPARE(value("x2"), 4.0);
        QCOMPARE(value("|x - 5|"), 3.0);
        QCOMPARE(value("2|x - 5|"), 6.0);
        QCOMPARE(value("5!"), 120.0);
        QCOMPARE(value("sqrt(16) + √9"), 7.0);
        QCOMPARE(value("x²"), 4.0);
        QCOMPARE(value("log(1000)"), 3.0);
        QCOMPARE(value("log(8, 2)"), 3.0);
        QCOMPARE(value("root(-8, 3)"), -2.0);
        QCOMPARE(value("(-8)^(1/3)"), -2.0);
        QCOMPARE(value("1e3 + 2e"), 1000.0 + 2 * M_E);
        QCOMPARE(value("6 ÷ 3 × 2 − 1"), 3.0);
        QVERIFY(qAbs(value("sin(pi/2)") - 1) < 1e-15);
        QVERIFY(qAbs(value("sin 2x") - std::sin(4.0)) < 1e-15);
        QVERIFY(qAbs(value("sin^2 x + cos^2 x") - 1) < 1e-15);
        QVERIFY(qAbs(value("xsinx") - 2 * std::sin(2.0)) < 1e-15);
        QVERIFY(qAbs(value("2pix") - 4 * M_PI) < 1e-12);
        QVERIFY(qAbs(value("sin(30)", true) - 0.5) < 1e-15);
        QVERIFY(qAbs(value("asin(0.5)", true) - 30) < 1e-12);
        QVERIFY(qAbs(value("e^(ln(x))") - 2) < 1e-15);
        QVERIFY(std::isnan(value("sqrt(-1)")));

        // A decimal comma reads as a point, except between a function's
        // arguments; several groups of three are thousands.
        QCOMPARE(value("2,5"), 2.5);
        QCOMPARE(value("2,5x + 0,25"), 5.25);
        QCOMPARE(value("(1,5)"), 1.5);
        QCOMPARE(value("max(1,5)"), 5.0);
        QCOMPARE(value("log(8,2)"), 3.0);
        QVERIFY(std::isnan(value("max(2,5 , 1)")));  // Three arguments.
        QCOMPARE(value("1,234,567.5"), 1234567.5);
        QCOMPARE(value(".5 + 2."), 2.5);
        QCOMPARE(value("1,5e2"), 150.0);
    }

    void reportsExpressionErrors() {
        QVERIFY(!Expression::compile("").isValid());
        QVERIFY(!Expression::compile("2 +").isValid());
        QVERIFY(!Expression::compile("(1 + 2").isValid());
        QVERIFY(!Expression::compile("|x", {"x"}).isValid());
        QVERIFY(!Expression::compile("foo(2)").isValid());
        QVERIFY(!Expression::compile("x").isValid());  // No variables allowed.
        QVERIFY(!Expression::compile("root(2)").isValid());
        QVERIFY(Expression::compile("foo(2)").error().contains("foo"));
        QCOMPARE(Expression::withoutAssignment("y = x^2"), QStringLiteral(" x^2"));
        QCOMPARE(Expression::withoutAssignment("f(x)=x"), QStringLiteral("x"));
    }

    void integrates() {
        const auto integral = [](const QString &text, double from, double to) {
            return integrate(Expression::compile(text, {QStringLiteral("x")}), from, to);
        };
        const double inf = std::numeric_limits<double>::infinity();
        QVERIFY(qAbs(integral("sin(x)", 0, M_PI).value - 2) < 1e-12);
        QVERIFY(qAbs(integral("x^2", 0, 1).value - 1.0 / 3) < 1e-14);
        QVERIFY(qAbs(integral("x^2", 1, 0).value + 1.0 / 3) < 1e-14);
        QVERIFY(qAbs(integral("e^(-x^2)", -inf, inf).value - std::sqrt(M_PI)) < 1e-9);
        QVERIFY(qAbs(integral("1/x^2", 1, inf).value - 1) < 1e-9);
        QVERIFY(qAbs(integral("e^x", -inf, 0).value - 1) < 1e-9);
        QVERIFY(qAbs(integral("1/sqrt(x)", 0, 1).value - 2) < 1e-6);
        QVERIFY(qAbs(integral("|x|", -1, 2).value - 2.5) < 1e-10);
        QVERIFY(integral("x", 3, 3).ok);
        QVERIFY(!integral("1/x", 0, inf).ok || !integral("1/x", 0, inf).converged);
        QVERIFY(!integral("sqrt(x)", -2, -1).ok);
    }

    void findsAntiderivatives() {
        QCOMPARE(antiderivative("sin(x)"), QStringLiteral("-cos(x)"));
        QCOMPARE(antiderivative("x^2"), QStringLiteral("x^3/3"));
        QCOMPARE(antiderivative("3x^2 - 2x + 1"), QStringLiteral("x^3 - x^2 + x"));
        QCOMPARE(antiderivative("y = 2x"), QStringLiteral("x^2"));
        QCOMPARE(antiderivative("1/x"), QStringLiteral("ln|x|"));
        QCOMPARE(antiderivative("e^(2x+1)"), QStringLiteral("e^(2x + 1)/2"));
        QCOMPARE(antiderivative("2^x"), QStringLiteral("2^x/ln(2)"));
        QCOMPARE(antiderivative("sqrt(x)"), QStringLiteral("2x^(3/2)/3"));
        QCOMPARE(antiderivative("(2x+1)^3"), QStringLiteral("(2x + 1)^4/8"));
        QCOMPARE(antiderivative("tan(x)"), QStringLiteral("-ln|cos(x)|"));
        QCOMPARE(antiderivative("x e^x"), QStringLiteral("x·e^x - e^x"));
        QCOMPARE(antiderivative("1/(x^2+1)"), QStringLiteral("atan(x)"));
        QCOMPARE(antiderivative("1/sqrt(1-x^2)"), QStringLiteral("asin(x)"));
        QCOMPARE(antiderivative("2x e^(x^2)"), QStringLiteral("e^(x^2)"));
        QCOMPARE(antiderivative("x(x^2+1)^5"), QStringLiteral("(x^2 + 1)^6/12"));
        QCOMPARE(antiderivative("sin(x)^2"), QStringLiteral("x/2 - sin(2x)/4"));

        // Whatever the form, each answer must differentiate back to f.
        const QStringList harder = {
            "x^2 sin(x)", "x ln(x)", "ln(x^2+1)", "atan(x)", "asin(x)", "1/(x^2-1)",
            "(x^2+1)/(x+1)", "1/((x-1)(x+2)(x+3))", "1/(x^2+2x+5)", "sqrt(x^2+4x+5)",
            "sqrt(1-x^2)", "e^x sin(x)", "cos(x)^3", "sin(x)^4", "sec(x)^2", "1/cos(x)",
            "|x|", "ln(x)/x", "e^x/(e^x+1)", "x^2 e^(-x)", "lg(x)", "sinh(2x)",
        };
        for (const QString &function : harder) {
            const QString found = antiderivative(function);
            QVERIFY2(!found.isEmpty(), qPrintable(function));
            const Expression f = Expression::compile(function, {"x"});
            const Expression F = Expression::compile(found, {"x"});
            QVERIFY2(F.isValid(), qPrintable(found));
            for (double x : {0.37, 0.81, 1.23}) {
                if (!std::isfinite(f.evaluate(x)))
                    continue;  // asin(1.23)
                const double h = 1e-5;
                const double slope = (F.evaluate(x + h) - F.evaluate(x - h)) / (2 * h);
                QVERIFY2(qAbs(slope - f.evaluate(x)) < 1e-5 * (1 + qAbs(f.evaluate(x))),
                         qPrintable(function + " → " + found));
            }
        }

        // No elementary antiderivative, or none this knows: no answer
        // rather than a wrong one.
        QVERIFY(antiderivative("e^(-x^2)").isEmpty());
        QVERIFY(antiderivative("sin(x)/x").isEmpty());
        QVERIFY(antiderivative("x^x").isEmpty());
        QVERIFY(antiderivative("sin(").isEmpty());
    }

    void evaluatesForTheInterface() {
        MathTools tools;
        QVariantMap result = tools.evaluate("ans * 2", false, 21);
        QVERIFY(result.value("ok").toBool());
        QCOMPARE(result.value("text").toString(), QStringLiteral("42"));
        QCOMPARE(tools.evaluate("sin(pi)", false, 0).value("text").toString(), QStringLiteral("0"));
        QCOMPARE(tools.evaluate("0 - 1234", false, 0).value("text").toString(), QStringLiteral("−1,234"));
        QVERIFY(!tools.evaluate("2 +", false, 0).value("ok").toBool());

        result = tools.integrate("y = 2x", "0", "pi/pi + 1");
        QVERIFY(result.value("ok").toBool());
        QCOMPARE(result.value("text").toString(), QStringLiteral("4"));
        QCOMPARE(result.value("antiderivative").toString(), QStringLiteral("x^2"));
        QVERIFY(!tools.integrate("e^(-x^2)", "0", "1").contains("antiderivative"));
        QVERIFY(!tools.integrate("x", "zzz", "1").value("ok").toBool());
        QCOMPARE(tools.checkFunction("sin(x)"), QString());
        QVERIFY(!tools.checkFunction("sin(").isEmpty());
    }

    void formatsNumbers() {
        QCOMPARE(Backend::formatNumber(133), QStringLiteral("133"));
        QCOMPARE(Backend::formatNumber(0.1 + 0.2), QStringLiteral("0.3"));
        QCOMPARE(Backend::formatNumber(-0.0), QStringLiteral("0"));
        QCOMPARE(Backend::formatNumber(1e15), QStringLiteral("1e+15"));
    }

    void loadsCurrentOmarchyTheme() {
        QTemporaryDir homeDirectory;
        QVERIFY(homeDirectory.isValid());

        const QByteArray originalHome = qgetenv("HOME");
        struct HomeRestorer {
            QByteArray value;
            ~HomeRestorer() { qputenv("HOME", value); }
        } restoreHome{originalHome};
        QVERIFY(qputenv("HOME", homeDirectory.path().toUtf8()));

        const QString themeDirectory = homeDirectory.path()
            + QStringLiteral("/.local/state/omarchy/current/theme");
        QVERIFY(QDir().mkpath(themeDirectory));

        QFile colorsFile(themeDirectory + QStringLiteral("/colors.toml"));
        QVERIFY(colorsFile.open(QIODevice::WriteOnly | QIODevice::Text));
        const QByteArray palette(
            "mode = \"light\" # a light theme\n"
            "accent = \"#112233\" # button accent\n"
            "selection = \"#445566\" # selection color\n"
            "background = \"#fefefe\" # canvas\n"
            "foreground = \"#101010\" # text\n");
        QCOMPARE(colorsFile.write(palette), qint64(palette.size()));
        colorsFile.close();

        Backend calculator;
        QCOMPARE(calculator.themeBackground(), QStringLiteral("#fefefe"));
        QCOMPARE(calculator.themeForeground(), QStringLiteral("#101010"));
        QCOMPARE(calculator.themeAccent(), QStringLiteral("#112233"));
        QCOMPARE(calculator.themeSelection(), QStringLiteral("#445566"));
        QVERIFY(!calculator.darkMode());

        QVERIFY(colorsFile.open(QIODevice::WriteOnly | QIODevice::Truncate | QIODevice::Text));
        const QByteArray invalidPalette(
            "mode = \"light\"\n"
            "background = \"not a color\" # invalid canvas\n"
            "foreground = #101010 # bare hex text\n");
        QCOMPARE(colorsFile.write(invalidPalette), qint64(invalidPalette.size()));
        colorsFile.close();

        Backend withInvalidColor;
        QCOMPARE(withInvalidColor.themeBackground(), QStringLiteral("#ffffff"));
        QCOMPARE(withInvalidColor.themeForeground(), QStringLiteral("#101010"));
        QCOMPARE(withInvalidColor.themeAccent(), QStringLiteral("#2077b2"));
        QCOMPARE(withInvalidColor.themeSelection(), QStringLiteral("#2077b2"));
        QVERIFY(!withInvalidColor.darkMode());
    }

    void assignsVariables() {
        MathTools tools;
        QVariantMap result = tools.evaluate("r = 2 + 3", false, 0);
        QVERIFY(result.value("ok").toBool());
        QCOMPARE(result.value("assign").toString(), QStringLiteral("r"));
        QCOMPARE(result.value("value").toDouble(), 5.0);

        QVariantMap variables{{"r", 5.0}, {"rate", 0.5}};
        result = tools.evaluate("2r + rate", false, 0, variables);
        QVERIFY(result.value("ok").toBool());
        QCOMPARE(result.value("value").toDouble(), 10.5);
        // Names may be used before functions run together, as on paper.
        QVERIFY(qAbs(tools.evaluate("pi r^2", false, 0, variables).value("value").toDouble()
                     - M_PI * 25) < 1e-12);
        QCOMPARE(tools.evaluate("Area = r ans", false, 2, variables).value("assign").toString(),
                 QStringLiteral("area"));

        QVERIFY(!tools.evaluate("sin = 3", false, 0).value("ok").toBool());
        QVERIFY(!tools.evaluate("pi = 3", false, 0).value("ok").toBool());
        QVERIFY(!tools.evaluate("ans = 3", false, 0).value("ok").toBool());
        QVERIFY(!tools.evaluate("q + 1", false, 0, variables).value("ok").toBool());
        QCOMPARE(MathTools::assignedName("x2 = 4"), QString());
    }

    void keepsTheScientificSession() {
        MathTools tools;
        QVariantMap session;
        session.insert("ans", 42.0);
        session.insert("variables", QVariantMap{{"r", 5.0}});
        session.insert("history", QVariantList{QVariantMap{{"expression", "6 × 7"}, {"result", "42"}}});
        tools.saveSession(session);

        const QVariantMap loaded = MathTools().loadSession();
        QCOMPARE(loaded.value("ans").toDouble(), 42.0);
        QCOMPARE(loaded.value("variables").toMap().value("r").toDouble(), 5.0);
        QCOMPARE(loaded.value("history").toList().first().toMap().value("expression").toString(),
                 QStringLiteral("6 × 7"));
    }

    void findsRootsAndTurningPoints() {
        auto analysis = analyzeFunction([](double x) { return x * x - 2; }, -10, 10);
        QCOMPARE(int(analysis.roots.size()), 2);
        QVERIFY(qAbs(analysis.roots[0] + std::sqrt(2.0)) < 1e-12);
        QVERIFY(qAbs(analysis.roots[1] - std::sqrt(2.0)) < 1e-12);
        QCOMPARE(int(analysis.extrema.size()), 1);
        QVERIFY(!analysis.extrema[0].maximum);
        QVERIFY(qAbs(analysis.extrema[0].x) < 1e-6);
        QVERIFY(qAbs(analysis.extrema[0].y + 2) < 1e-10);

        // Turning points are as exact as roots, not just to the half the
        // digits a flat curve gives away.
        analysis = analyzeFunction([](double x) { return x * x * x - 3 * x; }, -10, 10);
        QCOMPARE(int(analysis.extrema.size()), 2);
        QVERIFY(analysis.extrema[0].maximum);
        QVERIFY(qAbs(analysis.extrema[0].x + 1) < 1e-10);
        QVERIFY(qAbs(analysis.extrema[1].x - 1) < 1e-10);

        // A double root only touches the axis.
        analysis = analyzeFunction([](double x) { return (x - 0.3) * (x - 0.3); }, -5, 5);
        QCOMPARE(int(analysis.roots.size()), 1);
        QVERIFY(qAbs(analysis.roots[0] - 0.3) < 1e-6);

        // The sign change of tan at π/2 is an asymptote, not a root.
        analysis = analyzeFunction([](double x) { return std::tan(x); }, 1, 2);
        QCOMPARE(int(analysis.roots.size()), 0);

        analysis = analyzeFunction([](double x) { return std::sin(x); }, -10, 10);
        QCOMPARE(int(analysis.roots.size()), 7);
        QCOMPARE(int(analysis.extrema.size()), 6);
        QVERIFY(qAbs(analysis.roots[3]) < 1e-14);
        QVERIFY(qAbs(analysis.roots[4] - M_PI) < 1e-12);
    }

    void differentiates() {
        const auto cube = [](double x) { return x * x * x; };
        QVERIFY(qAbs(firstDerivative(cube, 2) - 12) < 1e-9);
        QVERIFY(qAbs(secondDerivative(cube, 2) - 12) < 1e-6);
        const auto sine = [](double x) { return std::sin(x); };
        QVERIFY(qAbs(firstDerivative(sine, 1) - std::cos(1.0)) < 1e-10);
        QVERIFY(qAbs(secondDerivative(sine, 1) + std::sin(1.0)) < 1e-6);
        QVERIFY(qAbs(firstDerivative([](double x) { return std::exp(x); }, 10) - std::exp(10.0))
                < 1e-9 * std::exp(10.0));
    }

    void solvesForTheInterface() {
        MathTools tools;
        QVariantMap result = tools.analyze("x^2 = 2", "-5", "5");
        QVERIFY(result.value("ok").toBool());
        QCOMPARE(result.value("roots").toList().size(), 2);
        QCOMPARE(result.value("roots").toList().at(1).toMap().value("text").toString(),
                 QStringLiteral("1.4142135623731"));
        QVERIFY(tools.analyze("cos x = x", "-pi", "pi").value("roots").toList().size() == 1);
        QCOMPARE(tools.analyze("x = 2,5", "-10", "10").value("roots").toList().first().toMap()
                     .value("text").toString(), QStringLiteral("2.5"));
        QVERIFY(!tools.analyze("x", "1", "1").value("ok").toBool());
        QVERIFY(!tools.analyze("sin(", "0", "1").value("ok").toBool());

        result = tools.differentiate("y = x^2", "3");
        QVERIFY(result.value("ok").toBool());
        QCOMPARE(result.value("yText").toString(), QStringLiteral("9"));
        QCOMPARE(result.value("slopeText").toString(), QStringLiteral("6"));
        QCOMPARE(result.value("curvatureText").toString(), QStringLiteral("2"));
        const Expression tangent = Expression::compile(result.value("tangent").toString(), {"x"});
        QVERIFY(tangent.isValid());
        QVERIFY(qAbs(tangent.evaluate(4.0) - 15) < 1e-8);
        QVERIFY(!tools.differentiate("1/x", "0").value("ok").toBool());
        QCOMPARE(equationAsFunction("f(x) = x"), QStringLiteral(" x"));
        QCOMPARE(equationAsFunction("x^2 = 2"), QStringLiteral("(x^2 ) - ( 2)"));
    }

    void calculatesInFixedWidths() {
        const auto run = [](const QString &text, int base = 10, int width = 64, bool isSigned = true) {
            const Programmer::Result result = Programmer::evaluateText(text, base, width, isSigned);
            if (!result.ok)
                qWarning() << text << result.error;
            return Programmer::format(result.bits, 10, width, isSigned, false);
        };
        QCOMPARE(run("2 + 3 * 4"), QStringLiteral("14"));
        QCOMPARE(run("0xff & 0b1010"), QStringLiteral("10"));
        QCOMPARE(run("1 << 4 | 1"), QStringLiteral("17"));
        QCOMPARE(run("5 xor 3"), QStringLiteral("6"));
        QCOMPARE(run("5^3"), QStringLiteral("6"));
        QCOMPARE(run("2 ** 10"), QStringLiteral("1024"));
        QCOMPARE(run("~0"), QStringLiteral("-1"));
        QCOMPARE(run("~0", 10, 64, false), QStringLiteral("18446744073709551615"));
        QCOMPARE(run("127 + 1", 10, 8), QStringLiteral("-128"));
        QCOMPARE(run("255 + 1", 10, 8, false), QStringLiteral("0"));
        QCOMPARE(run("-7 / 2"), QStringLiteral("-3"));
        QCOMPARE(run("-7 % 3"), QStringLiteral("-1"));
        QCOMPARE(run("-16 >> 2"), QStringLiteral("-4"));
        QCOMPARE(run("0x80 >> 4", 10, 8, false), QStringLiteral("8"));
        QCOMPARE(run("ff + a", 16), QStringLiteral("265"));
        QCOMPARE(run("add and 0xf0", 16), QStringLiteral("208"));
        QCOMPARE(run("1010 shl 1", 2), QStringLiteral("20"));
        QCOMPARE(run("1_000_000"), QStringLiteral("1000000"));
        QCOMPARE(run("5and3"), QStringLiteral("1"));

        QVERIFY(!Programmer::evaluateText("1 / 0", 10, 64, true).ok);
        QVERIFY(!Programmer::evaluateText("12", 2, 64, true).ok);
        QVERIFY(!Programmer::evaluateText("99999999999999999999", 10, 64, true).ok);
        QVERIFY(!Programmer::evaluateText("(1 + 2", 10, 64, true).ok);
        QVERIFY(!Programmer::evaluateText("", 10, 64, true).ok);
    }

    void showsProgrammerBases() {
        Programmer programmer;
        const QVariantMap result = programmer.evaluate("-5", 10, 16, true);
        QVERIFY(result.value("ok").toBool());
        QCOMPARE(result.value("hex").toString(), QStringLiteral("FFFB"));
        QCOMPARE(result.value("dec").toString(), QStringLiteral("−5"));
        QCOMPARE(result.value("oct").toString(), QStringLiteral("177 773"));
        QCOMPARE(result.value("bin").toString(), QStringLiteral("1111 1111 1111 1011"));
        QCOMPARE(result.value("bits").toList().size(), 16);
        QCOMPARE(result.value("bits").toList().at(2).toInt(), 0);
        QCOMPARE(programmer.evaluate("1234567", 10, 64, true).value("dec").toString(),
                 QStringLiteral("1,234,567"));
        QCOMPARE(programmer.evaluate("5", 10, 8, false).value("bin").toString(),
                 QStringLiteral("0101"));

        QCOMPARE(programmer.withBitFlipped(result.value("raw").toString(), 2, 10, 16, true),
                 QStringLiteral("-1"));
        QCOMPARE(programmer.withBitFlipped("0", 7, 16, 8, false), QStringLiteral("80"));
        QCOMPARE(programmer.convertEntry("255", 10, 16, 64, 64, true), QStringLiteral("FF"));
        QCOMPARE(programmer.convertEntry("FFFB", 16, 10, 16, 16, true), QStringLiteral("-5"));
        QCOMPARE(programmer.convertEntry("-1", 10, 10, 8, 32, true), QStringLiteral("-1"));
        QCOMPARE(programmer.convertEntry("300", 10, 10, 64, 8, false), QStringLiteral("44"));
        QCOMPARE(programmer.convertEntry("1 +", 10, 16, 64, 64, true), QStringLiteral("1 +"));
    }

    void convertsUnits() {
        const auto near = [](double a, double b) { return qAbs(a - b) <= 1e-9 * qMax(1.0, qAbs(b)); };
        QVERIFY(near(UnitConverter::convertValue("length", "in", "cm", 1), 2.54));
        QVERIFY(near(UnitConverter::convertValue("length", "mi", "km", 1), 1.609344));
        QVERIFY(near(UnitConverter::convertValue("temperature", "c", "f", 100), 212));
        QVERIFY(near(UnitConverter::convertValue("temperature", "f", "c", -40), -40));
        QVERIFY(near(UnitConverter::convertValue("temperature", "k", "c", 0), -273.15));
        QVERIFY(near(UnitConverter::convertValue("temperature", "r", "f", 491.67), 32));
        QVERIFY(near(UnitConverter::convertValue("mass", "lb", "kg", 1), 0.45359237));
        QVERIFY(near(UnitConverter::convertValue("data", "gib", "mb", 1), 1073.741824));
        QVERIFY(near(UnitConverter::convertValue("angle", "turn", "deg", 1), 360));
        QVERIFY(near(UnitConverter::convertValue("volume", "gal", "l", 1), 3.785411784));
        QVERIFY(std::isnan(UnitConverter::convertValue("length", "in", "kg", 1)));

        UnitConverter converter;
        QVERIFY(converter.categories().size() >= 10);
        for (const QVariant &category : converter.categories())
            QVERIFY(!converter.units(category.toMap().value("id").toString()).isEmpty());
        const QVariantMap result = converter.convert("length", "km", "2 * 1.5");
        QVERIFY(result.value("ok").toBool());
        QString metres;
        for (const QVariant &row : result.value("rows").toList()) {
            if (row.toMap().value("id") == QStringLiteral("m"))
                metres = row.toMap().value("text").toString();
        }
        QCOMPARE(metres, QStringLiteral("3,000"));
        QVERIFY(converter.convert("length", "km", "1,5").value("ok").toBool());
        QVERIFY(!converter.convert("length", "km", "2 +").value("ok").toBool());
        QVERIFY(!converter.convert("length", "km", "1/0").value("ok").toBool());
    }

    // Every formula solves back to each of its own quantities: solve for the
    // default unknown, then for each quantity in turn from all the others.
    void solvesEveryFormulaForEachQuantity() {
        Sciences sciences;
        int checked = 0;
        for (const QString &field : {QStringLiteral("geometry"), QStringLiteral("physics"), QStringLiteral("chemistry")}) {
            for (const QVariant &entry : sciences.calculators(field)) {
                const QString id = entry.toMap().value("id").toString();
                const QVariantMap calculator = sciences.calculator(id);
                // Names are read without case, so m and M would be one name.
                QSet<QString> names;
                for (const QVariant &var : calculator.value("variables").toList())
                    names.insert(var.toMap().value("id").toString().toLower());
                QCOMPARE(names.size(), calculator.value("variables").toList().size());
                if (!calculator.value("solvable").toBool())
                    continue;
                QVariantMap texts;
                for (const QVariant &var : calculator.value("variables").toList())
                    texts.insert(var.toMap().value("id").toString(), var.toMap().value("text"));
                const QString first = calculator.value("unknown").toString();
                const QVariantMap start = sciences.solve(id, texts, first);
                QVERIFY2(start.value("ok").toBool(), qPrintable(id + ": " + start.value("error").toString()));
                const QVariantMap numbers = start.value("numbers").toMap();
                for (auto it = numbers.begin(); it != numbers.end(); ++it)
                    texts.insert(it.key(), Sciences::plainScience(it.value().toDouble()));
                for (auto it = numbers.begin(); it != numbers.end(); ++it) {
                    const QVariantMap result = sciences.solve(id, texts, it.key());
                    QVERIFY2(result.value("ok").toBool(),
                             qPrintable(id + " for " + it.key() + ": " + result.value("error").toString()));
                    const double expected = it.value().toDouble();
                    const double got = result.value("value").toDouble();
                    QVERIFY2(qAbs(got - expected) <= 1e-6 * qMax(1e-12, qAbs(expected)),
                             qPrintable(QStringLiteral("%1 for %2: %3, expected %4").arg(id, it.key())
                                            .arg(got, 0, 'g', 12).arg(expected, 0, 'g', 12)));
                    ++checked;
                }
            }
        }
        QVERIFY(checked > 100);
    }

    void worksOutShapes() {
        Sciences sciences;
        QCOMPARE(sciences.calculators("physics").size(), 81);
        QVERIFY(sciences.calculators("geometry").size() >= 20);
        const auto output = [&](const QString &id, const QVariantMap &texts, int index) {
            const QVariantMap result = sciences.solve(id, texts);
            return result.value("outputs").toList().value(index).toMap().value("plain").toString().toDouble();
        };
        QVERIFY(qAbs(output("cylinder", {{"r", "1.5"}, {"h", "4"}}, 0) - 9 * M_PI) < 1e-9);
        QVERIFY(qAbs(output("triangle", {{"a", "3"}, {"b", "4"}, {"c", "5"}}, 0) - 6) < 1e-9);
        QVERIFY(qAbs(output("triangle", {{"a", "3"}, {"b", "4"}, {"c", "5"}}, 4) - 90) < 1e-9);
        QVERIFY(qAbs(output("polygon", {{"n", "6"}, {"a", "2"}}, 0) - 6 * std::sqrt(3.0)) < 1e-9);
        QVERIFY(qAbs(output("distance", {{"ax", "1"}, {"ay", "2"}, {"az", "0"}, {"bx", "4"}, {"by", "6"}, {"bz", "0"}}, 0) - 5) < 1e-12);
        QVERIFY(!sciences.solve("triangle", {{"a", "1"}, {"b", "2"}, {"c", "10"}}).value("ok").toBool());
        const QVariantMap bad = sciences.solve("cube", {{"a", "-2"}});
        QVERIFY(!bad.value("ok").toBool());
        QVERIFY(bad.value("errors").toMap().contains("a"));
        // Typed values may be expressions, with a decimal comma.
        QVERIFY(qAbs(output("circle", {{"r", "2,5"}}, 0) - 5) < 1e-12);
        QVERIFY(qAbs(sciences.solve("force", {{"m", "2*5"}, {"a", "3"}}, "F").value("value").toDouble() - 30) < 1e-9);
        // An angle in degrees, and the smaller of two possible angles.
        QVERIFY(qAbs(sciences.solve("malus", {{"I", "75"}, {"Iz", "100"}}, "th").value("value").toDouble() - 30) < 1e-6);
        // The positive root of a quadratic: s = 3t + t².
        QVERIFY(qAbs(sciences.solve("displacement", {{"s", "40"}, {"u", "3"}, {"a", "2"}}, "t").value("value").toDouble() - 5) < 1e-9);
        QVERIFY(!sciences.solve("contraction", {{"Lz", "100"}, {"L", "150"}}, "v").value("ok").toBool());
    }

    void drawsEveryScene() {
        Sciences sciences;
        for (const QString &field : {QStringLiteral("geometry"), QStringLiteral("physics"), QStringLiteral("chemistry")}) {
            for (const QVariant &entry : sciences.calculators(field)) {
                const QString id = entry.toMap().value("id").toString();
                for (double phase : {0.0, 0.3, 0.7}) {
                    const SceneView::Geometry geometry = SceneView::build(sciences.scene(id, {}, phase), Qt::white);
                    QVERIFY2(!geometry.faces.empty(), qPrintable(id));
                }
            }
        }
        // Every primitive builds.
        const QVariantList scene = {
            QVariantMap{{"type", "box"}, {"center", QVariantList{0, 0, 0}}, {"size", QVariantList{1, 1, 1}}},
            QVariantMap{{"type", "sphere"}, {"center", QVariantList{0, 0, 0}}, {"radius", 1}},
            QVariantMap{{"type", "cylinder"}, {"from", QVariantList{0, 0, 0}}, {"to", QVariantList{0, 1, 0}}, {"radius", 1}},
            QVariantMap{{"type", "arrow"}, {"from", QVariantList{0, 0, 0}}, {"to", QVariantList{1, 0, 0}}},
            QVariantMap{{"type", "torus"}, {"center", QVariantList{0, 0, 0}}, {"radius", 2}, {"tube", 0.5}},
            QVariantMap{{"type", "line"}, {"from", QVariantList{0, 0, 0}}, {"to", QVariantList{1, 0, 0}}},
            QVariantMap{{"type", "label"}, {"at", QVariantList{0, 0, 0}}, {"text", "A"}},
        };
        const SceneView::Geometry geometry = SceneView::build(scene, Qt::white);
        QCOMPARE(geometry.faces.size(), size_t(6 + 180 + (24 + 2) + (12 + 2 + 14 + 1) + 28 * 12));
        QCOMPARE(geometry.lines.size(), size_t(1));
        QCOMPARE(geometry.labels.size(), size_t(1));
    }

    // The working: the formula turned round for the unknown, the numbers put
    // in, and the answer; by search when the unknown appears twice.
    void showsTheWorking() {
        Sciences sciences;
        const auto lines = [&](const QString &id, const QVariantMap &texts, const QString &unknown,
                               const QVariantMap &units = {}) {
            QStringList list;
            for (const QVariant &step : sciences.solve(id, texts, unknown, units).value("steps").toList())
                list << step.toMap().value("text").toString();
            return list;
        };
        QCOMPARE(lines("newton", {{"Fp", "120"}, {"Fr", "40"}, {"m", "20"}}, "a"),
                 QStringList({"F₁ − F₂ = m·a", "a = (F₁ − F₂) / m", "a = (120 − 40) / 20", "a = 4 m/s²"}));
        QCOMPARE(lines("parallel", {{"ra", "10"}, {"rb", "20"}}, "R").at(1), QStringLiteral("R = 1 / (1 / R₁ + 1 / R₂)"));
        QCOMPARE(lines("malus", {{"I", "75"}, {"Iz", "100"}}, "th").at(1), QStringLiteral("θ = acos(√(I / I₀))"));
        // Already alone: no rearranging to show.
        QCOMPARE(lines("force", {{"m", "10"}, {"a", "5"}}, "F"),
                 QStringList({"F = m·a", "F = 10·5", "F = 50 N"}));
        const QStringList quadratic = lines("displacement", {{"s", "40"}, {"u", "3"}, {"a", "2"}}, "t");
        QCOMPARE(quadratic.at(1), QStringLiteral("40 = 3·t + 0.5·2·t²"));
        QCOMPARE(quadratic.at(2), QStringLiteral("t = 5 s"));

        // Every rearranged formula gives the answer the search found.
        for (const QString &field : {QStringLiteral("geometry"), QStringLiteral("physics"), QStringLiteral("chemistry")}) {
            for (const QVariant &entry : sciences.calculators(field)) {
                const QVariantMap calculator = sciences.calculator(entry.toMap().value("id").toString());
                if (!calculator.value("solvable").toBool())
                    continue;
                QVariantMap texts;
                for (const QVariant &var : calculator.value("variables").toList())
                    texts.insert(var.toMap().value("id").toString(), var.toMap().value("text"));
                const QVariantMap result = sciences.solve(calculator.value("id").toString(), texts,
                                                          calculator.value("unknown").toString());
                QVERIFY2(result.value("steps").toList().size() >= 2, qPrintable(calculator.value("id").toString()));
            }
        }

        // Shapes show each measure's working on one line.
        const QVariantMap cylinder = sciences.solve("cylinder", {{"r", "1.5"}, {"h", "4"}});
        QCOMPARE(cylinder.value("outputs").toList().at(0).toMap().value("working").toString(),
                 QStringLiteral("V = π·r²·h = π·1.5²·4 = 28.274334"));
        const QVariantMap triangle = sciences.solve("triangle", {{"a", "3"}, {"b", "4"}, {"c", "5"}});
        QVERIFY(triangle.value("outputs").toList().at(4).toMap().value("working").toString().endsWith("= 90°"));
    }

    void plotsOneQuantityAgainstAnother() {
        Sciences sciences;
        // T = 2π√(L/g) against L, through the point L = 1.
        const QVariantMap pendulum = sciences.graph("pendulum", {{"L", 1}, {"g", 9.80665}}, "T", "L");
        QVERIFY(pendulum.value("ok").toBool());
        const Expression curve = Expression::compile(pendulum.value("function").toString(), {"x"});
        QVERIFY2(curve.isValid(), qPrintable(pendulum.value("function").toString()));
        QVERIFY(qAbs(curve.evaluate(1.0) - 2.0064092925) < 1e-9);
        QVERIFY(qAbs(curve.evaluate(4.0) - 2 * 2.0064092925) < 1e-9);
        QCOMPARE(pendulum.value("to").toDouble(), 2.0);
        // Angles are degrees in the formula and radians on the graph.
        const QVariantMap malus = sciences.graph("malus", {{"Iz", 100}, {"th", 30}}, "I", "th");
        const Expression light = Expression::compile(malus.value("function").toString(), {"x"});
        QVERIFY(qAbs(light.evaluate(60.0) - 25) < 1e-9);
        // Constants of any size read back: F = k·q₁q₂/r² against r.
        const QVariantMap coulomb = sciences.graph("coulomb", {{"qa", 1e-6}, {"qb", 1e-6}, {"r", 0.1}}, "F", "r");
        QVERIFY(qAbs(Expression::compile(coulomb.value("function").toString(), {"x"}).evaluate(0.1) - 0.89875517923) < 1e-9);
        // A shape plots its first measure.
        const QVariantMap cube = sciences.graph("cube", {{"a", 2}}, "", "a");
        QVERIFY(qAbs(Expression::compile(cube.value("function").toString(), {"x"}).evaluate(3.0) - 27) < 1e-9);
        // The unknown twice over can't be written as a curve.
        QVERIFY(!sciences.graph("displacement", {{"s", 40}, {"u", 3}, {"a", 2}}, "t", "a").value("ok").toBool());
    }

    void worksOutSolutions() {
        Sciences sciences;
        // A molar mass can be a formula: 9 g of water is half a mole.
        const QVariantMap water = sciences.solve("moles", {{"m", "9.0075"}, {"mm", "H2O"}}, "n");
        QVERIFY2(water.value("ok").toBool(), qPrintable(water.value("error").toString()));
        QVERIFY(qAbs(water.value("value").toDouble() - 0.5) < 1e-3);
        QCOMPARE(water.value("steps").toList().first().toMap().value("text").toString(), QStringLiteral("M(H₂O) = 18.015 g/mol"));
        QVERIFY(!sciences.solve("moles", {{"m", "9"}, {"mm", "Xx"}}, "n").value("ok").toBool());
        // 250 mL of 2 mol/L made up to 1 mol/L needs 500 mL in all.
        QCOMPARE(sciences.solve("dilution", {{"ca", "2"}, {"va", "250"}, {"cb", "1"}}, "vb", {{"va", "mL"}, {"vb", "mL"}})
                     .value("text").toString(), QStringLiteral("500"));
        QVERIFY(qAbs(sciences.solve("ph", {{"H", "10^(-3)"}}, "pH").value("value").toDouble() - 3) < 1e-12);
        QVERIFY(qAbs(sciences.solve("ph", {{"pH", "2.5"}}, "H").value("value").toDouble() - std::pow(10, -2.5)) < 1e-12);
    }

    void typesInOtherUnits() {
        Sciences sciences;
        QCOMPARE(sciences.unitChoices("m/s").first().toString(), QStringLiteral("m/s"));
        QVERIFY(sciences.unitChoices("m/s").contains("km/h"));
        QVERIFY(sciences.unitChoices("Ω").contains("kΩ"));
        QVERIFY(sciences.unitChoices("").isEmpty());
        // 90 km in 2 h is 12.5 m/s, shown as 45 km/h.
        const QVariantMap result = sciences.solve("velocity", {{"d", "90"}, {"t", "2"}}, "v",
                                                  {{"d", "km"}, {"t", "h"}, {"v", "km/h"}});
        QVERIFY(result.value("ok").toBool());
        QCOMPARE(result.value("text").toString(), QStringLiteral("45"));
        QCOMPARE(result.value("unit").toString(), QStringLiteral("km/h"));
        QCOMPARE(result.value("numbers").toMap().value("v").toDouble(), 12.5);
        QCOMPARE(result.value("steps").toList().first().toMap().value("text").toString(),
                 QStringLiteral("90 km = 90,000 m, 2 h = 7,200 s"));
        // 4.7 kΩ and 2 mA give 9.4 V.
        QCOMPARE(sciences.solve("ohm", {{"I", "2"}, {"R", "4.7"}}, "V", {{"I", "mA"}, {"R", "kΩ"}})
                     .value("value").toDouble(), 9.4);
        // An unknown unit is the SI one.
        QCOMPARE(Sciences::unitFactor("m", "parsec?"), 1.0);
    }

    void colorsResistorsByTheirValue() {
        const auto bands = [](double ohms) { return Sciences::resistorBands(ohms).join(' '); };
        QCOMPARE(bands(4700), QStringLiteral("yellow violet red gold"));
        QCOMPARE(bands(10), QStringLiteral("brown black black gold"));
        QCOMPARE(bands(6), QStringLiteral("blue black gold gold"));
        QCOMPARE(bands(0.47), QStringLiteral("yellow violet silver gold"));
        QCOMPARE(bands(1e6), QStringLiteral("brown black green gold"));
        QCOMPARE(bands(220), QStringLiteral("red red brown gold"));
        // Rounded to two digits, carrying over: 996 Ω is 1.0 kΩ.
        QCOMPARE(bands(996), QStringLiteral("brown black red gold"));
        QCOMPARE(bands(6.6667), QStringLiteral("blue violet gold gold"));
        QCOMPARE(bands(0), QStringLiteral("brown black silver gold"));
    }

    void formatsScienceNumbers() {
        QCOMPARE(Sciences::formatScience(0), QStringLiteral("0"));
        QCOMPARE(Sciences::formatScience(1234.5), QStringLiteral("1,234.5"));
        QCOMPARE(Sciences::formatScience(-0.25), QStringLiteral("−0.25"));
        QCOMPARE(Sciences::formatScience(6.6743e-11), QStringLiteral("6.6743 × 10⁻¹¹"));
        QCOMPARE(Sciences::formatScience(8.987551787e16), QStringLiteral("8.987552 × 10¹⁶"));
        QCOMPARE(Sciences::plainScience(6.6743e-11), QStringLiteral("6.6743*10^(-11)"));
        QCOMPARE(Sciences::plainScience(2.5), QStringLiteral("2.5"));
    }

    void readsFormulas() {
        const auto mass = [](const QString &formula) {
            Chemistry::Counts counts;
            QString error;
            return Chemistry::parseFormula(formula, &counts, &error) ? Chemistry::molarMass(counts) : -1.0;
        };
        QVERIFY(qAbs(mass("H2O") - 18.015) < 1e-3);
        QVERIFY(qAbs(mass("Ca(OH)2") - 74.092) < 1e-3);
        QVERIFY(qAbs(mass("CuSO4·5H2O") - 249.68) < 0.01);
        QVERIFY(qAbs(mass("CuSO4*5H2O") - 249.68) < 0.01);
        QVERIFY(qAbs(mass("K4[Fe(CN)6]") - 368.35) < 0.01);
        QVERIFY(qAbs(mass("H₂SO₄") - 98.072) < 1e-3);
        QVERIFY(qAbs(mass("NaCl(aq)") - 58.44) < 0.01);
        QCOMPARE(mass("Xx2"), -1.0);
        QCOMPARE(mass("h2o"), -1.0);
        QCOMPARE(mass("Ca(OH2"), -1.0);

        Chemistry::Counts counts;
        QString error;
        QVERIFY(Chemistry::parseFormula("SO4^2-", &counts, &error));
        QCOMPARE(counts.value("+"), -2);
        QVERIFY(Chemistry::parseFormula("Fe+++", &counts, &error));
        QCOMPARE(counts.value("+"), 3);
        QCOMPARE(Chemistry::hillFormula({{"O", 1}, {"C", 2}, {"H", 6}}), QStringLiteral("C2H6O"));
        QCOMPARE(Chemistry::hillFormula({{"S", 1}, {"O", 4}, {"H", 2}}), QStringLiteral("H2O4S"));
        QCOMPARE(Chemistry::prettyFormula("CuSO4*5H2O"), QStringLiteral("CuSO₄·5H₂O"));
        QCOMPARE(Chemistry::prettyFormula("SO4^2-"), QStringLiteral("SO₄²⁻"));
        QCOMPARE(Chemistry::prettyFormula("Na+"), QStringLiteral("Na⁺"));
    }

    void balancesReactions() {
        Chemistry chemistry;
        const auto equation = [&](const QString &text) {
            const QVariantMap result = chemistry.analyze(text);
            return result.value("ok").toBool() ? result.value("equation").toString()
                                               : "error: " + result.value("error").toString();
        };
        QCOMPARE(equation("CH4 + O2 = CO2 + H2O"), QStringLiteral("CH₄ + 2O₂ → CO₂ + 2H₂O"));
        QCOMPARE(equation("Fe + O2 -> Fe2O3"), QStringLiteral("4Fe + 3O₂ → 2Fe₂O₃"));
        QCOMPARE(equation("2H2 + 5O2 → H2O"), QStringLiteral("2H₂ + O₂ → 2H₂O"));
        QCOMPARE(equation("KMnO4 + HCl = KCl + MnCl2 + H2O + Cl2"),
                 QStringLiteral("2KMnO₄ + 16HCl → 2KCl + 2MnCl₂ + 8H₂O + 5Cl₂"));
        QCOMPARE(equation("Cu + Ag^+ = Cu^2+ + Ag"), QStringLiteral("Cu + 2Ag⁺ → Cu²⁺ + 2Ag"));
        QCOMPARE(equation("Na+ + Cl- = NaCl"), QStringLiteral("Na⁺ + Cl⁻ → NaCl"));
        QCOMPARE(equation("C6H12O6 + O2 = CO2 + H2O"), QStringLiteral("C₆H₁₂O₆ + 6O₂ → 6CO₂ + 6H₂O"));
        QVERIFY(equation("H2 = O2").startsWith("error: "));
        QVERIFY(equation("H2 + O2 = H2O2 + H2O").startsWith("error: "));
        QVERIFY(equation("H2O = H2O + O2").startsWith("error: "));
        QVERIFY(equation("H2 + = H2O").startsWith("error: "));

        const QVariantMap compound = chemistry.analyze("H2SO4");
        QVERIFY(compound.value("ok").toBool());
        QCOMPARE(compound.value("kind").toString(), QStringLiteral("compound"));

        const QVariantMap amounts = chemistry.amounts("CH4 + O2 = CO2 + H2O", 0, "16,04");
        QVERIFY(amounts.value("ok").toBool());
        const QVariantList rows = amounts.value("rows").toList();
        QCOMPARE(rows.size(), 4);
        QCOMPARE(rows[1].toMap().value("molesText").toString(), QStringLiteral("1.999626"));
    }

    void knowsThePeriodicTable() {
        Chemistry chemistry;
        const QVariantList table = chemistry.elements();
        QCOMPARE(table.size(), 118);
        // Every element has its own cell.
        QSet<QString> cells;
        for (const QVariant &entry : table) {
            const QVariantMap map = entry.toMap();
            cells.insert(QStringLiteral("%1,%2").arg(map.value("row").toInt()).arg(map.value("column").toInt()));
            QVERIFY(map.value("column").toInt() >= 0 && map.value("column").toInt() < 18);
        }
        QCOMPARE(cells.size(), 118);

        const auto element = [&](int z) { return chemistry.element(z); };
        QCOMPARE(element(26).value("configuration").toString(), QStringLiteral("[Ar] 3d⁶ 4s²"));
        QCOMPARE(element(29).value("configuration").toString(), QStringLiteral("[Ar] 3d¹⁰ 4s¹"));
        QCOMPARE(element(24).value("configuration").toString(), QStringLiteral("[Ar] 3d⁵ 4s¹"));
        QCOMPARE(element(8).value("configuration").toString(), QStringLiteral("[He] 2s² 2p⁴"));
        QCOMPARE(element(1).value("configuration").toString(), QStringLiteral("1s¹"));
        QCOMPARE(element(79).value("configuration").toString(), QStringLiteral("[Xe] 4f¹⁴ 5d¹⁰ 6s¹"));
        QCOMPARE(element(11).value("shells").toString(), QStringLiteral("2, 8, 1"));
        QCOMPARE(element(26).value("group").toInt(), 8);
        QCOMPARE(element(26).value("period").toInt(), 4);
        QCOMPARE(element(26).value("block").toString(), QStringLiteral("d"));
        QCOMPARE(element(53).value("group").toInt(), 17);
        QCOMPARE(element(72).value("group").toInt(), 4);
        QCOMPARE(element(2).value("block").toString(), QStringLiteral("s"));
        QCOMPARE(element(118).value("group").toInt(), 18);
        QVERIFY(!chemistry.element(0).value("ok").toBool());
        QVERIFY(!element(6).value("scene").toList().isEmpty());
    }

    void findsTheLimitingReactant() {
        Chemistry chemistry;
        // 2H₂ + O₂ → 2H₂O with 4 g of hydrogen and 16 g of oxygen: the
        // oxygen runs out first, making 18 g of water and leaving 2 g of H₂.
        const QVariantMap result = chemistry.reacting("H2 + O2 = H2O", {{"0", "4"}, {"1", "16"}});
        QVERIFY(result.value("ok").toBool());
        QCOMPARE(result.value("limiting").toInt(), 1);
        const QVariantList rows = result.value("rows").toList();
        const double runs = 16 / (2 * 15.999);
        const auto grams = [&](int row, const char *key) {
            return rows[row].toMap().value(key).toString().remove(',').toDouble();
        };
        QVERIFY(qAbs(grams(2, "massText") - runs * 2 * (2 * 1.008 + 15.999)) < 1e-5);
        QVERIFY(qAbs(grams(0, "leftText") - (4 - runs * 2 * 2 * 1.008)) < 1e-5);
        QVERIFY(!chemistry.reacting("H2 + O2 = H2O", {}).value("ok").toBool());
        QVERIFY(!chemistry.reacting("H2 + O2 = H2O", {{"0", "-1"}}).value("ok").toBool());
    }

    // The textbook example graph: A–F with the weights from Dijkstra's
    // article.
    static QVariantList classicGraph() {
        const int pairs[][3] = {{0, 1, 7}, {0, 2, 9}, {0, 5, 14}, {1, 2, 10}, {1, 3, 15},
                                {2, 3, 11}, {2, 5, 2}, {3, 4, 6}, {4, 5, 9}};
        QVariantList edges;
        for (const auto &p : pairs)
            edges << QVariantMap{{"a", p[0]}, {"b", p[1]}, {"w", p[2]}};
        return edges;
    }

    void runsGraphAlgorithms() {
        GraphLab lab;
        QCOMPARE(GraphLab::nodeName(0), QStringLiteral("A"));
        QCOMPARE(GraphLab::nodeName(27), QStringLiteral("B1"));
        QCOMPARE(lab.algorithms().size(), 10);
        const QVariantList g = classicGraph();

        const QVariantMap dijkstra = lab.run("dijkstra", 6, g, false, 0, 4);
        QVERIFY(dijkstra.value("ok").toBool());
        QCOMPARE(dijkstra.value("total").toDouble(), 20.0);
        QCOMPARE(dijkstra.value("path").toList(), QVariantList({0, 2, 5, 4}));
        QVERIFY(dijkstra.value("steps").toList().size() >= 4);

        const QVariantMap bellman = lab.run("bellman", 6, g, false, 0, 4);
        QCOMPARE(bellman.value("total").toDouble(), 20.0);

        QCOMPARE(lab.run("kruskal", 6, g, false).value("total").toDouble(), 33.0);
        QCOMPARE(lab.run("prim", 6, g, false, 0).value("total").toDouble(), 33.0);
        QCOMPARE(lab.run("kruskal", 6, g, false).value("edges").toList().size(), 5);

        const QVariantMap bfs = lab.run("bfs", 6, g, false, 0, 3);
        QCOMPARE(bfs.value("summary").toString().section('\n', 0, 0), QStringLiteral("Order: A, B, C, F, D, E"));
        QCOMPARE(bfs.value("path").toList(), QVariantList({0, 1, 3}));
        QCOMPARE(lab.run("dfs", 6, g, false, 0).value("summary").toString(), QStringLiteral("Order: A, B, C, D, E, F"));

        // Tasks: A before B and C, both before D.
        const QVariantList tasks{QVariantMap{{"a", 0}, {"b", 1}}, QVariantMap{{"a", 0}, {"b", 2}},
                                 QVariantMap{{"a", 1}, {"b", 3}}, QVariantMap{{"a", 2}, {"b", 3}}};
        QCOMPARE(lab.run("topological", 4, tasks, true).value("path").toList(), QVariantList({0, 1, 2, 3}));
        QVERIFY(!lab.run("topological", 4, tasks, false).value("ok").toBool());
        QVariantList loop = tasks;
        loop << QVariantMap{{"a", 3}, {"b", 0}};
        QVERIFY(lab.run("topological", 4, loop, true).value("summary").toString().contains("cycle"));
        QVERIFY(lab.run("cycle", 4, loop, true).value("summary").toString().startsWith("Cycle: A → B → D → A"));
        QVERIFY(lab.run("cycle", 4, tasks, true).value("summary").toString().startsWith("No cycle"));
        // The same edges undirected do close a cycle: A–B–D–C–A.
        QVERIFY(lab.run("cycle", 4, tasks, false).value("summary").toString().startsWith("Cycle"));

        // Two separate pieces, and a directed loop that is one strong component.
        const QVariantList pieces{QVariantMap{{"a", 0}, {"b", 1}}, QVariantMap{{"a", 2}, {"b", 3}}};
        QCOMPARE(lab.run("components", 4, pieces, false).value("summary").toString(), QStringLiteral("2 connected components"));
        QCOMPARE(lab.run("components", 4, loop, true).value("summary").toString(),
                 QStringLiteral("1 strongly connected components"));

        // A triangle needs three colours; a square only two.
        const QVariantList triangle{QVariantMap{{"a", 0}, {"b", 1}}, QVariantMap{{"a", 1}, {"b", 2}},
                                    QVariantMap{{"a", 2}, {"b", 0}}};
        QCOMPARE(lab.run("coloring", 3, triangle, false).value("summary").toString(), QStringLiteral("3 colours used"));
        const QVariantList square{QVariantMap{{"a", 0}, {"b", 1}}, QVariantMap{{"a", 1}, {"b", 2}},
                                  QVariantMap{{"a", 2}, {"b", 3}}, QVariantMap{{"a", 3}, {"b", 0}}};
        QCOMPARE(lab.run("coloring", 4, square, false).value("summary").toString(), QStringLiteral("2 colours used"));

        // Negative weights: Dijkstra refuses, Bellman–Ford copes and
        // catches a negative cycle.
        const QVariantList negative{QVariantMap{{"a", 0}, {"b", 1}, {"w", 4}}, QVariantMap{{"a", 0}, {"b", 2}, {"w", 5}},
                                    QVariantMap{{"a", 2}, {"b", 1}, {"w", -3}}};
        QVERIFY(!lab.run("dijkstra", 3, negative, true, 0, 1).value("ok").toBool());
        QCOMPARE(lab.run("bellman", 3, negative, true, 0, 1).value("total").toDouble(), 2.0);
        QVariantList trap = negative;
        trap << QVariantMap{{"a", 1}, {"b", 2}, {"w", 1}};
        QVERIFY(lab.run("bellman", 3, trap, true, 0, 1).value("summary").toString().contains("negative cycle"));

        // Unreachable, empty, and an edge to a node that isn't there.
        QVERIFY(lab.run("dijkstra", 4, pieces, false, 0, 3).value("summary").toString().contains("can't be reached"));
        QVERIFY(!lab.run("bfs", 0, {}, false).value("ok").toBool());
        QVERIFY(lab.run("bfs", 2, {QVariantMap{{"a", 0}, {"b", 9}}}, false).value("ok").toBool());
    }

    // Molecules come out in the shapes chemistry predicts.
    void shapesMolecules() {
        Chemistry chemistry;
        const auto centers = [](const QVariantMap &compound, const QString &color) {
            QList<QVector3D> list;
            for (const QVariant &item : compound.value("scene").toList()) {
                const QVariantMap map = item.toMap();
                if (map.value("type") == QStringLiteral("sphere") && map.value("color") == color) {
                    const QVariantList c = map.value("center").toList();
                    list << QVector3D(c[0].toFloat(), c[1].toFloat(), c[2].toFloat());
                }
            }
            return list;
        };
        const auto angle = [](QVector3D centre, QVector3D a, QVector3D b) {
            const QVector3D u = (a - centre).normalized(), w = (b - centre).normalized();
            return std::acos(std::clamp(double(QVector3D::dotProduct(u, w)), -1.0, 1.0)) * 180 / M_PI;
        };
        const QString hydrogen = "#f2f2f2", oxygen = "#f0403a", carbon = "#8c8c8c";

        const QVariantMap water = chemistry.compound("H2O");
        QCOMPARE(water.value("structure").toString(), QStringLiteral("known"));
        QCOMPARE(water.value("name").toString(), QStringLiteral("Water"));
        const auto waterH = centers(water, hydrogen);
        QCOMPARE(waterH.size(), 2);
        const double bent = angle(centers(water, oxygen).first(), waterH[0], waterH[1]);
        QVERIFY2(bent > 98 && bent < 116, qPrintable(QString::number(bent)));

        const QVariantMap dioxide = chemistry.compound("CO2");
        const auto o2 = centers(dioxide, oxygen);
        QVERIFY(angle(centers(dioxide, carbon).first(), o2[0], o2[1]) > 170);

        const QVariantMap methane = chemistry.compound("CH4");
        const auto hs = centers(methane, hydrogen);
        QCOMPARE(hs.size(), 4);
        for (int i = 1; i < 4; ++i) {
            const double a = angle(centers(methane, carbon).first(), hs[0], hs[i]);
            QVERIFY2(qAbs(a - 109.47) < 6, qPrintable(QString::number(a)));
        }

        const QVariantMap benzene = chemistry.compound("C6H6");
        QCOMPARE(benzene.value("name").toString(), QStringLiteral("Benzene"));
        QCOMPARE(centers(benzene, hydrogen).size(), 6);

        // Not in the list: a structure is guessed, with every atom drawn.
        const QVariantMap guessed = chemistry.compound("C3H7Cl");
        QCOMPARE(guessed.value("structure").toString(), QStringLiteral("approximate"));
        QCOMPARE(centers(guessed, hydrogen).size(), 7);
        QCOMPARE(centers(guessed, carbon).size(), 3);
        QVERIFY(!chemistry.compound("Qq").value("ok").toBool());
    }

private:
    QTemporaryDir m_settingsDirectory;
};

QTEST_MAIN(OmacalcTest)
#include "omacalc_tests.moc"
