#ifndef SNAPX_SHORTCUTS_MATHEXPRESSIONEVALUATOR_H
#define SNAPX_SHORTCUTS_MATHEXPRESSIONEVALUATOR_H

#include <QString>

#include <optional>

namespace snow_shot::shortcuts {

struct MathEvaluationResult {
    QString expression;
    QString formattedValue;
};

[[nodiscard]] std::optional<MathEvaluationResult> evaluateMathExpression(const QString& input);

} // namespace snow_shot::shortcuts

#endif // SNAPX_SHORTCUTS_MATHEXPRESSIONEVALUATOR_H
