#include "MathParser.h"
#include <QRegularExpression>
#include <QDebug>
#include <QPointF>

MathParser::MathParser() {
    constants["pi"] = M_PI;
    constants["e"] = M_E;
    constants["π"] = M_PI;
    logPattern = QRegularExpression("^log([0-9]+(\\.?[0-9]*)?)?$");
    functionNames = {
        "sin", "cos", "tan", "tg", "cot", "ctg",
        "asin", "acos", "atan",
        "sinh", "cosh", "tanh", "tgh", "coth", "ctgh",
        "sqrt", "cbrt", "abs",
        "exp", "log", "log10", "ln", "lg",
        "floor", "ceil", "round",
        "sign", "rad", "deg"
    };
}

double MathParser::evaluate(const QString &expression, double x) {
    try {
        QString expr = expression.trimmed();
        if (expr.isEmpty()) return 0.0;

        QVector<Token> tokens = tokenize(expr);
        if (tokens.isEmpty()) return 0.0;

        QVector<Token> rpn = shuntingYard(tokens);
        if (rpn.isEmpty()) return 0.0;

        return evaluateRPN(rpn, x);
    } catch (const std::exception &e) {
        qDebug() << "MathParser error:" << e.what();
        return std::numeric_limits<double>::quiet_NaN();
    }
}

bool MathParser::validate(const QString &expression, QString &error) {
    try {
        QString expr = expression.trimmed();
        if (expr.isEmpty()) {
            error = "Пустое выражение";
            return false;
        }

        QVector<Token> tokens = tokenize(expr);
        if (tokens.isEmpty()) {
            error = "Не удалось разобрать выражение";
            return false;
        }

        int parenCount = 0;
        for (const Token &token : tokens) {
            if (token.type == LEFT_PAREN) parenCount++;
            else if (token.type == RIGHT_PAREN) parenCount--;

            if (parenCount < 0) {
                error = "Несбалансированные скобки";
                return false;
            }
        }

        if (parenCount > 0) {
            error = "Незакрытые скобки";
            return false;
        }

        return true;
    } catch (const std::exception &e) {
        error = QString("Ошибка: %1").arg(e.what());
        return false;
    }
}

QVector<QString> MathParser::supportedFunctions() {
    return {
        "sin(x)", "cos(x)", "tan(x)", "tg(x)", "cot(x)", "ctg(x)",
        "asin(x)", "acos(x)", "atan(x)", "atg(x)",
        "sinh(x)", "cosh(x)", "tanh(x)", "tgh(x)", "coth(x)", "ctgh(x)",
        "sqrt(x)", "cbrt(x)", "abs(x)",
        "exp(x)", "log(x)", "log10(x)", "ln(x)", "lg(x)",
        "floor(x)", "ceil(x)", "round(x)",
        "sign(x)", "rad(x)", "deg(x)"
    };
}

QVector<QString> MathParser::supportedConstants() {
    return {"pi", "e", "π"};
}

QVector<MathParser::Token> MathParser::tokenize(const QString &expression) {
    QVector<Token> tokens;
    QString current;

    for (int i = 0; i < expression.length(); i++) {
        QChar c = expression[i];
        if (c.isSpace()) continue;
        if (c.isDigit() || c == '.') {
            current += c;
            while (i + 1 < expression.length() &&
                   (expression[i + 1].isDigit() || expression[i + 1] == '.')) {
                current += expression[++i];
            }

            Token token;
            token.type = NUMBER;
            token.value = current;
            token.numericValue = current.toDouble();
            tokens.append(token);
            current.clear();
            continue;
        }
        if (c.isLetter()) {
            current += c;
            while (i + 1 < expression.length() &&
                   (expression[i + 1].isLetter() || expression[i + 1].isDigit())) {
                current += expression[++i];
            }

            Token token;
            QString base;

            if (current == "x" || current == "X") {
                token.type = VARIABLE;
                token.value = "x";
            } else if (isFunction(current, base)) {
                token.type = FUNCTION;
                token.value = current;
                token.funcArgument = base;
            } else if (isConstant(current)) {
                token.type = CONSTANT;
                token.value = current;
                token.numericValue = getConstantValue(current);
            } else {
                throw std::runtime_error(QString("Неизвестная функция %1").arg(current).toStdString());
            }

            tokens.append(token);
            current.clear();
            continue;
        }
        if (c == '-') {
            bool isUnary = false;
            if (tokens.isEmpty()) {
                isUnary = true;
            } else {
                TokenType lastType = tokens.last().type;
                if (lastType == OPERATOR || lastType == LEFT_PAREN) {
                    isUnary = true;
                }
            }

            if (isUnary) {
                Token token;
                token.type = OPERATOR;
                token.value = "u-";
                token.precedence = 5;
                token.rightAssociative = true;
                tokens.append(token);
            } else {
                Token token;
                token.type = OPERATOR;
                token.value = "-";
                token.precedence = getPrecedence("-");
                token.rightAssociative = false;
                tokens.append(token);
            }
            continue;
        }
        if (isOperator(c) && c != '-') {
            Token token;
            token.type = OPERATOR;
            token.value = QString(c);
            token.precedence = getPrecedence(QString(c));
            token.rightAssociative = (c == '^');
            tokens.append(token);
            continue;
        }
        if (c == '(') {
            Token token;
            token.type = LEFT_PAREN;
            token.value = "(";
            tokens.append(token);
            continue;
        }

        if (c == ')') {
            Token token;
            token.type = RIGHT_PAREN;
            token.value = ")";
            tokens.append(token);
            continue;
        }

        throw std::runtime_error(QString("Неизвестный символ: %1").arg(c).toStdString());
    }

    return tokens;
}

QVector<MathParser::Token> MathParser::shuntingYard(const QVector<Token> &tokens) {
    QVector<Token> output;
    QStack<Token> operators;

    for (const Token &token : tokens) {
        switch (token.type) {
        case NUMBER:
        case VARIABLE:
        case CONSTANT:
            output.append(token);
            break;

        case FUNCTION:
            operators.push(token);
            break;

        case LEFT_PAREN:
            operators.push(token);
            break;

        case RIGHT_PAREN:
            while (!operators.isEmpty() && operators.top().type != LEFT_PAREN) {
                output.append(operators.pop());
            }
            if (operators.isEmpty()) {
                throw std::runtime_error("Несбалансированные скобки");
            }
            operators.pop();
            if (!operators.isEmpty() && operators.top().type == FUNCTION) {
                output.append(operators.pop());
            }
            break;

        case OPERATOR:
            while (!operators.isEmpty() && operators.top().type == OPERATOR) {
                if ((!token.rightAssociative && token.precedence <= operators.top().precedence) ||
                    (token.rightAssociative && token.precedence < operators.top().precedence)) {
                    output.append(operators.pop());
                } else {
                    break;
                }
            }
            operators.push(token);
            break;
        }
    }

    while (!operators.isEmpty()) {
        if (operators.top().type == LEFT_PAREN) {
            throw std::runtime_error("Несбалансированные скобки");
        }
        output.append(operators.pop());
    }

    return output;
}

double MathParser::evaluateRPN(const QVector<Token> &rpn, double x) {//передача аргумента функции
    QStack<double> stack;

    for (const Token &token : rpn) {
        switch (token.type) {
        case NUMBER:
            stack.push(token.numericValue);
            break;

        case CONSTANT:
            stack.push(token.numericValue);
            break;

        case VARIABLE:
            stack.push(x);
            break;

        case FUNCTION: {
            if (stack.isEmpty()) {
                throw std::runtime_error("Недостаточно операндов для функции");
            }
            double arg = stack.pop();
            double result = callFunction(token.value, token.funcArgument, arg);
            stack.push(result);
            break;
        }

        case OPERATOR: {
            if (token.value == "u-") {
                if (stack.isEmpty()) {
                    throw std::runtime_error("Недостаточно операндов для унарного оператора");
                }
                double a = stack.pop();
                stack.push(-a);
            } else {
                if (stack.size() < 2) {
                    throw std::runtime_error("Недостаточно операндов для оператора");
                }
                double b = stack.pop();
                double a = stack.pop();
                double result = 0.0;

                if (token.value == "+") result = a + b;
                else if (token.value == "-") result = a - b;
                else if (token.value == "*") result = a * b;
                else if (token.value == "/") {
                    if (b == 0.0) throw std::runtime_error("Деление на ноль");
                    result = a / b;
                }
                else if (token.value == "^") result = std::pow(a, b);
                else if (token.value == "%") {
                    if (b == 0.0) throw std::runtime_error("Деление на ноль");
                    result = std::fmod(a, b);
                }

                stack.push(result);
            }
            break;
        }

        default:
            throw std::runtime_error("Неизвестный тип токена");
        }
    }

    if (stack.size() != 1) {
        throw std::runtime_error("Некорректное выражение");
    }

    return stack.top();
}

bool MathParser::isOperator(QChar c) const {
    return c == '+' || c == '-' || c == '*' || c == '/' || c == '^' || c == '%';
}

bool MathParser::isFunction(const QString &str, QString &base) const {
    QString strLower = str.toLower();

    if (functionNames.contains(strLower)) {
        return true;
    }

    QRegularExpressionMatch match = logPattern.match(strLower);
    if (match.hasMatch()) {
        base = match.captured(1);
        return true;
    }

    return false;
}

bool MathParser::parseLogFunction(const QString &str, QString &funcName, QString &base) const {
    QString strLower = str.toLower();
    QRegularExpressionMatch match = logPattern.match(strLower);

    if (match.hasMatch()) {
        funcName = "log";
        base = match.captured(1);
        return true;
    }

    return false;
}

bool MathParser::isConstant(const QString &str) const {
    return constants.contains(str.toLower());
}

double MathParser::getConstantValue(const QString &str) const {
    return constants.value(str.toLower(), 0.0);
}

double MathParser::callFunction(const QString &func, const QString &argument, double value) const {
    QString f = func.toLower();
    if (f == "sin") return std::sin(value);
    if (f == "cos") return std::cos(value);
    if (f == "tan" || f == "tg") {
        double cos_val = std::cos(value);
        if (std::abs(cos_val) < 1e-10) {
            return (std::sin(value) >= 0) ?
                       std::numeric_limits<double>::infinity() :
                       -std::numeric_limits<double>::infinity();
        }
        return std::tan(value);
    }
    if (f == "cot" || f == "ctg") {
        double sin_val = std::sin(value);
        if (std::abs(sin_val) < 1e-10) {
            return (std::cos(value) >= 0) ?
                       std::numeric_limits<double>::infinity() :
                       -std::numeric_limits<double>::infinity();
        }
        return std::cos(value) / sin_val;
    }
    if (f == "asin") return std::asin(value);
    if (f == "acos") return std::acos(value);
    if (f == "atan") return std::atan(value);
    if (f == "sinh") return std::sinh(value);
    if (f == "cosh") return std::cosh(value);
    if (f == "tanh") return std::tanh(value);
    if (f == "coth" || f == "ctgh") {
        if (value == 0) throw std::runtime_error("coth(0) не определен");
        return std::cosh(value) / std::sinh(value);
    }
    if (f == "sqrt") {
        if (value < 0) throw std::runtime_error("Квадратный корень из отрицательного числа");
        return std::sqrt(value);
    }
    if (f == "cbrt") return std::cbrt(value);
    if (f == "abs") return std::abs(value);
    if (f == "exp") return std::exp(value);

    if (f == "log") {
        if (argument.isEmpty()) {
            if (value <= 0) throw std::runtime_error("Логарифм неположительного числа");
            return std::log(value);
        }
        else {
            bool ok;
            double base = argument.toDouble(&ok);
            if (!ok || base <= 0 || base == 1) {
                throw std::runtime_error("Неверное основание логарифма");
            }
            if (value <= 0) throw std::runtime_error("Логарифм неположительного числа");
            return std::log(value) / std::log(base);
        }
    }
    if (f == "log10") {
        if (value <= 0) throw std::runtime_error("Логарифм неположительного числа");
        return std::log10(value);
    }
    if (f == "ln") {
        if (value <= 0) throw std::runtime_error("Логарифм неположительного числа");
        return std::log(value);
    }
    if (f == "lg") {
        if (value <= 0) throw std::runtime_error("Логарифм неположительного числа");
        return std::log10(value);
    }

    if (f == "floor") return std::floor(value);
    if (f == "ceil") return std::ceil(value);
    if (f == "round") return std::round(value);
    if (f == "sign") return (value > 0) - (value < 0);
    if (f == "rad") return value * M_PI / 180.0;
    if (f == "deg") return value * 180.0 / M_PI;

    QString funcName, base;
    if (parseLogFunction(func, funcName, base)) {
        return callFunction(funcName, base, value);
    }

    throw std::runtime_error(QString("Неизвестная функция: %1").arg(func).toStdString());
}

int MathParser::getPrecedence(const QString &op) const {
    if (op == "^") return 5;
    if (op == "u-") return 4;
    if (op == "*" || op == "/" || op == "%") return 3;
    if (op == "+" || op == "-") return 2;
    return 1;
}

QVector<QPointF> MathParser::calculateDerivative(const QString &expression,
                                                 double from, double to,
                                                 int points, double h) {
    QVector<QPointF> derivativePoints;

    if (points < 2) {
        qWarning() << "Недостаточно точек для вычисления производной";
        return derivativePoints;
    }

    if (h <= 0) {
        h = 1e-5;
    }

    QString error;
    if (!validate(expression, error)) {
        qWarning() << "Ошибка валидации выражения:" << error;
        return derivativePoints;
    }

    double step = (to - from) / (points - 1);

    for (int i = 0; i < points; i++) {
        double x = from + i * step;
        double derivative = 0.0;

        try {
            // f'(x) ≈ (f(x+h) - f(x-h)) / (2h) центральная разность  - производная

            double f_x_plus_h = evaluate(expression, x + h);
            double f_x_minus_h = evaluate(expression, x - h);

            if (std::isnan(f_x_plus_h) || std::isnan(f_x_minus_h) ||
                !std::isfinite(f_x_plus_h) || !std::isfinite(f_x_minus_h)) {
                double f_x = evaluate(expression, x);
                double f_x_h = evaluate(expression, x + h);

                if (!std::isnan(f_x) && !std::isnan(f_x_h) &&
                    std::isfinite(f_x) && std::isfinite(f_x_h)) {
                    derivative = (f_x_h - f_x) / h;
                } else {
                    derivative = std::numeric_limits<double>::quiet_NaN();
                }
            } else {
                derivative = (f_x_plus_h - f_x_minus_h) / (2.0 * h);
            }

            if (!std::isnan(derivative) && std::isfinite(derivative)) {
                derivativePoints.append(QPointF(x, derivative));
            } else {
                derivativePoints.append(QPointF(x, std::numeric_limits<double>::quiet_NaN()));
            }

        } catch (const std::exception &e) {
            qDebug() << "Ошибка вычисления производной в точке x =" << x << ":" << e.what();
            derivativePoints.append(QPointF(x, std::numeric_limits<double>::quiet_NaN()));
        }
    }

    for (auto& point : derivativePoints) {
        if (!std::isnan(point.y()) && std::abs(point.y()) > 1e6) {
            if (point.y() > 0) {
                point.setY(1e6);
            } else {
                point.setY(-1e6);
            }
        }
    }

    return derivativePoints;
}
