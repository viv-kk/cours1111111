#ifndef MATHPARSER_H
#define MATHPARSER_H

#include <QString>
#include <QMap>
#include <QVector>
#include <QStack>
#include <cmath>
#include <QRegularExpression>

class QRegularExpression;

class MathParser {
public:
    MathParser();

    double evaluate(const QString &expression, double x);
    bool validate(const QString &expression, QString &error);

    QVector<QPointF> calculateDerivative(const QString &expression,
                                         double from, double to,
                                         int points = 100,
                                         double h = 1e-5);

    static QVector<QString> supportedFunctions();
    static QVector<QString> supportedConstants();

private:
    enum TokenType {
        NUMBER,
        VARIABLE,
        FUNCTION,
        OPERATOR,
        LEFT_PAREN,
        RIGHT_PAREN,
        CONSTANT
    };

    struct Token {
        TokenType type;
        QString value;
        double numericValue;
        int precedence;
        bool rightAssociative;
        QString funcArgument;
    };

    QVector<Token> tokenize(const QString &expression);
    QVector<Token> shuntingYard(const QVector<Token> &tokens);
    double evaluateRPN(const QVector<Token> &rpn, double x);

    bool isOperator(QChar c) const;
    bool isFunction(const QString &str) const;
    bool isFunction(const QString &str, QString &base) const;
    bool isConstant(const QString &str) const;
    double getConstantValue(const QString &str) const;
    double callFunction(const QString &func, const QString &argument, double value) const;
    int getPrecedence(const QString &op) const;
    bool parseLogFunction(const QString &str, QString &funcName, QString &base) const;

    QMap<QString, double> constants;
    QVector<QString> functionNames;
    QRegularExpression logPattern;

};

#endif
