#include "snapx/shortcuts/mathexpressionevaluator.h"

#include <cmath>

namespace snow_shot::shortcuts {
namespace {

struct EvalValue {
    double value = 0.0;
    bool isPercent = false;
};

class Parser final {
  public:
    explicit Parser(QString expr) : m_expr(std::move(expr)) {}

    std::optional<double> parse() {
        double val = 0.0;
        if (!parseExpr(&val)) {
            return std::nullopt;
        }
        skipWs();
        if (m_pos != m_expr.size() || !std::isfinite(val)) {
            return std::nullopt;
        }
        return val;
    }

  private:
    static constexpr int kMaxDepth = 64;

    void skipWs() {
        while (m_pos < m_expr.size() && m_expr.at(m_pos).isSpace()) {
            ++m_pos;
        }
    }

    struct DepthGuard {
        int& depth;
        explicit DepthGuard(int& d) : depth(d) { ++depth; }
        ~DepthGuard() { --depth; }
    };

    bool parseNumberOrParen(double* out) {
        if (m_depth >= kMaxDepth) {
            return false;
        }
        DepthGuard guard(m_depth);
        skipWs();
        if (m_pos < m_expr.size() && m_expr.at(m_pos) == QLatin1Char('(')) {
            ++m_pos;
            if (!parseExpr(out)) {
                return false;
            }
            skipWs();
            if (m_pos >= m_expr.size() || m_expr.at(m_pos) != QLatin1Char(')')) {
                return false;
            }
            ++m_pos;
            return true;
        }

        const qsizetype start = m_pos;
        bool hasDigit = false;
        bool hasDot = false;
        while (m_pos < m_expr.size()) {
            const QChar ch = m_expr.at(m_pos);
            if (ch.isDigit()) {
                hasDigit = true;
                ++m_pos;
            } else if (ch == QLatin1Char('.') && !hasDot) {
                hasDot = true;
                ++m_pos;
            } else {
                break;
            }
        }
        if (!hasDigit) {
            return false;
        }
        bool ok = false;
        const double parsed = m_expr.mid(start, m_pos - start).toDouble(&ok);
        if (!ok || !std::isfinite(parsed)) {
            return false;
        }
        *out = parsed;
        return true;
    }

    bool parseUnary(EvalValue* out) {
        if (m_depth >= kMaxDepth) {
            return false;
        }
        DepthGuard guard(m_depth);
        skipWs();
        if (m_pos < m_expr.size() && m_expr.at(m_pos) == QLatin1Char('+')) {
            ++m_pos;
            return parseUnary(out);
        }
        if (m_pos < m_expr.size() && m_expr.at(m_pos) == QLatin1Char('-')) {
            ++m_pos;
            if (!parseUnary(out)) {
                return false;
            }
            out->value = -out->value;
            return true;
        }

        double val = 0.0;
        if (!parseNumberOrParen(&val)) {
            return false;
        }
        bool isPct = false;
        skipWs();
        while (m_pos < m_expr.size() && m_expr.at(m_pos) == QLatin1Char('%')) {
            val /= 100.0;
            isPct = true;
            ++m_pos;
            skipWs();
        }
        out->value = val;
        out->isPercent = isPct;
        return true;
    }

    bool parseTerm(EvalValue* out) {
        EvalValue left;
        if (!parseUnary(&left)) {
            return false;
        }
        while (true) {
            skipWs();
            if (m_pos >= m_expr.size()) {
                break;
            }
            const QChar op = m_expr.at(m_pos);
            if (op != QLatin1Char('*') && op != QLatin1Char('/')) {
                break;
            }
            ++m_pos;
            EvalValue right;
            if (!parseUnary(&right)) {
                return false;
            }
            if (op == QLatin1Char('/')) {
                if (right.value == 0.0) {
                    return false;
                }
                left.value /= right.value;
            } else {
                left.value *= right.value;
            }
            left.isPercent = false;
        }
        *out = left;
        return true;
    }

    bool parseExpr(double* out) {
        EvalValue leftTerm;
        if (!parseTerm(&leftTerm)) {
            return false;
        }
        double left = leftTerm.value;
        while (true) {
            skipWs();
            if (m_pos >= m_expr.size()) {
                break;
            }
            const QChar op = m_expr.at(m_pos);
            if (op != QLatin1Char('+') && op != QLatin1Char('-')) {
                break;
            }
            ++m_pos;
            EvalValue right;
            if (!parseTerm(&right)) {
                return false;
            }
            const double delta = right.isPercent ? (left * right.value) : right.value;
            left = (op == QLatin1Char('+')) ? (left + delta) : (left - delta);
        }
        *out = left;
        return true;
    }

    QString m_expr;
    qsizetype m_pos = 0;
    int m_depth = 0;
};

QString formatResultNumber(double value) {
    if (std::abs(value) < 1e-12) {
        return QStringLiteral("0");
    }
    const double rounded = std::round(value);
    if (std::abs(value - rounded) < 1e-10 && std::abs(rounded) < 1e15) {
        return QString::number(static_cast<qint64>(rounded));
    }
    QString text = QString::number(value, 'g', 12);
    return text;
}

} // namespace

std::optional<MathEvaluationResult> evaluateMathExpression(const QString& input) {
    QString normalized = input.trimmed();
    if (normalized.isEmpty()) {
        return std::nullopt;
    }
    normalized.replace(QChar(0x00D7), QLatin1Char('*')); // ×
    normalized.replace(QChar(0x00F7), QLatin1Char('/')); // ÷
    normalized.replace(QChar(0xFF08), QLatin1Char('(')); // （
    normalized.replace(QChar(0xFF09), QLatin1Char(')')); // ）

    bool hasOperator = false;
    for (const QChar ch : normalized) {
        if (ch == QLatin1Char('+') || ch == QLatin1Char('-') || ch == QLatin1Char('*') ||
            ch == QLatin1Char('/') || ch == QLatin1Char('%')) {
            hasOperator = true;
            continue;
        }
        if (ch.isDigit() || ch == QLatin1Char('.') || ch == QLatin1Char('(') ||
            ch == QLatin1Char(')') || ch.isSpace()) {
            continue;
        }
        return std::nullopt;
    }
    if (!hasOperator) {
        return std::nullopt;
    }

    Parser parser(normalized);
    const std::optional<double> value = parser.parse();
    if (!value.has_value()) {
        return std::nullopt;
    }
    return MathEvaluationResult{normalized, formatResultNumber(*value)};
}

} // namespace snow_shot::shortcuts
