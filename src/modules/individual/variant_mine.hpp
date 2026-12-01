#pragma once
// Система оценки кредитоспособности заемщика.
// Проездов Константин Михайлович, группа УИБО-02-25.

#include <string>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cctype>
#include "../../json.hpp"

namespace TaskVariant {

    inline constexpr double MAX_INCOME = 1e9;   // 10^9 по ТЗ
    inline constexpr double MAX_ASSETS = 1e12;  // 10^12 по ТЗ

    struct Input {
        double      monthly_income = 0.0; // месячный_доход: [0; 10^9]
        double      monthly_payments = 0.0; // ежемесячные_платежи: [0; monthly_income]
        double      assets = 0.0; // активы: [0; 10^12]
        double      liabilities = 0.0; // обязательства: [0; assets]
        std::string credit_history;         // "хорошая", "средняя", "плохая"
        std::string parse_error;
    };

    struct Output {
        double      coverage_ratio = 0.0; // Коэффициент покрытия
        double      debt_load = 0.0; // Долговая нагрузка (%)
        std::string credit_rating;        // Кредитный рейтинг ("A", "B", "C", "D")
    };

    namespace detail {
        enum class Read { Ok, Missing, InvalidType };

        inline Read read_number(const std::string& body, const std::string& key, double& value) {
            const std::string quoted = "\"" + key + "\"";
            size_t p = body.find(quoted);
            if (p == std::string::npos) return Read::Missing;
            p += quoted.size();

            while (p < body.size() && std::isspace((unsigned char)body[p])) ++p;
            if (p >= body.size() || body[p] != ':') return Read::Missing;
            ++p;
            while (p < body.size() && std::isspace((unsigned char)body[p])) ++p;
            if (p >= body.size()) return Read::InvalidType;

            char c = body[p];
            if (!(c == '-' || (c >= '0' && c <= '9'))) return Read::InvalidType;

            const char* begin = body.c_str() + p;
            char* end = nullptr;
            double v = std::strtod(begin, &end);
            if (end == begin || !std::isfinite(v)) return Read::InvalidType;

            size_t q = p + (size_t)(end - begin);
            while (q < body.size() && std::isspace((unsigned char)body[q])) ++q;
            if (q < body.size() && body[q] != ',' && body[q] != '}') return Read::InvalidType;

            value = v;
            return Read::Ok;
        }

        inline Read read_string(const std::string& body, const std::string& key, std::string& value) {
            const std::string quoted = "\"" + key + "\"";
            size_t p = body.find(quoted);
            if (p == std::string::npos) return Read::Missing;
            p += quoted.size();

            while (p < body.size() && std::isspace((unsigned char)body[p])) ++p;
            if (p >= body.size() || body[p] != ':') return Read::Missing;
            ++p;
            while (p < body.size() && std::isspace((unsigned char)body[p])) ++p;
            if (p >= body.size() || body[p] != '"') return Read::InvalidType;
            ++p;

            std::string res;
            while (p < body.size() && body[p] != '"') {
                if (body[p] == '\\' && p + 1 < body.size()) {
                    ++p;
                }
                res.push_back(body[p]);
                ++p;
            }
            if (p >= body.size() || body[p] != '"') return Read::InvalidType;
            ++p;

            while (p < body.size() && std::isspace((unsigned char)body[p])) ++p;
            if (p < body.size() && body[p] != ',' && body[p] != '}') return Read::InvalidType;

            value = res;
            return Read::Ok;
        }
    }

    // 1. Разбор JSON-запроса
    inline Input parse(const std::string& body) {
        Input in{};
        size_t first = body.find_first_not_of(" \t\r\n");
        size_t last = body.find_last_not_of(" \t\r\n");
        if (first == std::string::npos || body[first] != '{' || body[last] != '}') {
            in.parse_error = "request body must be a JSON object";
            return in;
        }

        auto take_num = [&](const std::string& key, double& dst) {
            if (!in.parse_error.empty()) return;
            auto r = detail::read_number(body, key, dst);
            if (r == detail::Read::Missing)     in.parse_error = "missing field: " + key;
            if (r == detail::Read::InvalidType) in.parse_error = key + " must be a number";
            };

        take_num("monthly_income", in.monthly_income);
        take_num("monthly_payments", in.monthly_payments);
        take_num("assets", in.assets);
        take_num("liabilities", in.liabilities);

        if (in.parse_error.empty()) {
            auto r = detail::read_string(body, "credit_history", in.credit_history);
            if (r == detail::Read::Missing)     in.parse_error = "missing field: credit_history";
            if (r == detail::Read::InvalidType) in.parse_error = "credit_history must be a string";
        }
        return in;
    }

    // 2. Валидация входных данных по условиям из задания
    inline std::string validate(const Input& in) {
        if (!in.parse_error.empty())
            return in.parse_error;

        if (!(in.monthly_income >= 0.0 && in.monthly_income <= MAX_INCOME))
            return "monthly_income must be in [0, 1e9]";

        if (!(in.monthly_payments >= 0.0 && in.monthly_payments <= in.monthly_income))
            return "monthly_payments must be in [0, monthly_income]";

        if (!(in.assets >= 0.0 && in.assets <= MAX_ASSETS))
            return "assets must be in [0, 1e12]";

        if (!(in.liabilities >= 0.0 && in.liabilities <= in.assets))
            return "liabilities must be in [0, assets]";

        if (in.credit_history != "хорошая" &&
            in.credit_history != "средняя" &&
            in.credit_history != "плохая") {
            return "credit_history must be 'хорошая', 'средняя', or 'плохая'";
        }

        return "";
    }

    // 3. Алгоритм скоринга
    inline Output calculate(const Input& in) {
        Output out{};

        // Шаг 1: Расчет коэффициента покрытия долга (активы / обязательства)
        if (in.liabilities > 0.0) {
            out.coverage_ratio = in.assets / in.liabilities;
        }
        else {
            out.coverage_ratio = (in.assets > 0.0) ? 999.99 : 1.00;
        }

        // Шаг 2: Определение уровня долговой нагрузки ((платежи / доход) * 100%)
        if (in.monthly_income > 0.0) {
            out.debt_load = (in.monthly_payments / in.monthly_income) * 100.0;
        }
        else {
            out.debt_load = 0.0;
        }

        // Шаг 3: Присвоение базового кредитного рейтинга по шкале (3 = A, 2 = B, 1 = C, 0 = D)
        int score = 0;
        if (out.coverage_ratio >= 2.5 && out.debt_load <= 25.0) {
            score = 3; // A
        }
        else if (out.coverage_ratio >= 1.5 && out.debt_load <= 40.0) {
            score = 2; // B
        }
        else if (out.coverage_ratio >= 1.1 && out.debt_load <= 60.0) {
            score = 1; // C
        }
        else {
            score = 0; // D
        }

        // Шаг 4: Учет кредитной истории
        if (in.credit_history == "средняя") {
            score -= 1;
        }
        else if (in.credit_history == "плохая") {
            score -= 2;
        }

        if (score < 0) score = 0;
        if (score > 3) score = 3;

        // Шаг 5: Формирование комплексной оценки
        switch (score) {
        case 3:  out.credit_rating = "A"; break;
        case 2:  out.credit_rating = "B"; break;
        case 1:  out.credit_rating = "C"; break;
        default: out.credit_rating = "D"; break;
        }

        return out;
    }

    // 4. Формирование JSON-ответа по формату задания
    inline std::string to_json(const Output& out) {
        char buf_cov[64];
        char buf_load[64];
        std::snprintf(buf_cov, sizeof(buf_cov), "Коэффициент покрытия: %.2f", out.coverage_ratio);
        std::snprintf(buf_load, sizeof(buf_load), "Долговая нагрузка: %.2f%%", out.debt_load);

        JObj o;
        o.str("coverage_ratio", buf_cov);
        o.str("debt_load", buf_load);
        o.str("credit_rating", "Кредитный рейтинг: " + out.credit_rating);
        return o.str();
    }

}