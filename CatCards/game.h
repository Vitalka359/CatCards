#pragma once
#include "deck.h"
#include <algorithm>
#include <array>
#include <numeric>
#include <random>
constexpr int N = sizeof(deck) / sizeof(Card);
constexpr int years[] = {98, 11, 14, 17, 20};
struct Game {
    std::array<int, N> order{};
    std::array<int, N> answer{};
    int pos = 0, end = N, choice = 0;
    bool review = false;
    int correct(int year = 0) const {
        int n = 0;
        for (int i = 0; i < N; i++)
            if ((!year || deck[i].year == year) && answer[i] == deck[i].year)
                ++n;
        return n;
    }
    int answered() const { return N - std::count(answer.begin(), answer.end(), 0); }
    int left() const { return end - pos - (choice != 0); }
    void start(std::mt19937 &rng, bool retry = false) {
        if (!retry)
            answer.fill(0);
        review = retry;
        end = pos = choice = 0;
        for (int i = 0; i < N; i++)
            if (!retry || answer[i] != deck[i].year)
                order[end++] = i;
        std::shuffle(order.begin(), order.begin() + end, rng);
    }
    bool done() const { return pos == end; }
    const Card &current() const { return deck[order[pos]]; }
    static bool isStandard(int value) {
        return std::find(std::begin(years), std::end(years), value) != std::end(years);
    }
    void pick(int y) {
        if (done() || choice || !isStandard(y))
            return;
        choice = y;
        if (!review)
            answer[order[pos]] = y;
    }
    void advance() {
        if (!choice)
            return;
        if (review && choice != current().year) {
            std::rotate(order.begin() + pos, order.begin() + pos + 1, order.begin() + end);
        } else
            ++pos;
        choice = 0;
    }
    // Only the active prefix of order is meaningful during review.
    const wchar_t *validationError() const {
        if (end < 0 || end > N || pos < 0 || pos > end || (!review && end != N))
            return L"Недопустимая длина очереди или позиция карточки.";
        if (choice && (done() || !isStandard(choice)))
            return L"Неверный ответ на текущей карточке.";
        for (int y : answer)
            if ((review || y != 0) && !isStandard(y))
                return L"Неизвестный стандарт или незавершённый основной раунд.";
        if (review && end != N - correct())
            return L"Размер очереди разбора не совпадает с числом ошибок.";
        std::array<bool, N> seen{};
        for (int i = 0; i < end; ++i) {
            const int id = order[i];
            if (id < 0 || id >= N || seen[id])
                return L"Повтор или неверный индекс карточки.";
            seen[id] = true;
            if (review) {
                if (answer[id] == deck[id].year)
                    return L"В разбор попала верно решённая карточка.";
            } else if (i < pos ? answer[id] == 0 : answer[id] != (i == pos ? choice : 0)) {
                return L"Ответы не соответствуют позиции в раунде.";
            }
        }
        return nullptr;
    }
    bool valid() const { return validationError() == nullptr; }
};
