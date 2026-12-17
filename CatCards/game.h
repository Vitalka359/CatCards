#pragma once
#include "deck.h"
#include <algorithm>
#include <array>
#include <iterator>
#include <random>

struct Game {
    static constexpr int cardCount = static_cast<int>(std::size(deck));
    static constexpr int standards[] = {98, 11, 14, 17, 20};

    std::array<int, cardCount> order{};
    std::array<int, cardCount> answer{};
    int pos = 0, end = cardCount, choice = 0;
    bool review = false;
    int correct(int year = 0) const {
        int count = 0;
        for (int i = 0; i < cardCount; i++)
            if ((!year || deck[i].year == year) && answer[i] == deck[i].year)
                ++count;
        return count;
    }
    int answered() const { return cardCount - static_cast<int>(std::count(answer.begin(), answer.end(), 0)); }
    void start(std::mt19937 &rng, bool retry = false) {
        if (!retry)
            answer.fill(0);
        review = retry;
        end = pos = choice = 0;
        for (int i = 0; i < cardCount; i++)
            if (!retry || answer[i] != deck[i].year)
                order[end++] = i;
        std::shuffle(order.begin(), order.begin() + end, rng);
    }
    bool done() const { return pos == end; }
    const Card &current() const { return deck[order[pos]]; }
    static bool isStandard(int value) {
        return std::find(std::begin(standards), std::end(standards), value) != std::end(standards);
    }
    void pick(int year) {
        if (done() || choice || !isStandard(year))
            return;
        choice = year;
        if (!review)
            answer[order[pos]] = year;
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
        if (end < 0 || end > cardCount || pos < 0 || pos > end || (!review && end != cardCount))
            return L"Недопустимая длина очереди или позиция карточки.";
        if (choice && (done() || !isStandard(choice)))
            return L"Неверный ответ на текущей карточке.";
        for (int year : answer)
            if ((review || year != 0) && !isStandard(year))
                return L"Неизвестный стандарт или незавершённый основной раунд.";
        if (review && end != cardCount - correct())
            return L"Размер очереди разбора не совпадает с числом ошибок.";
        std::array<bool, cardCount> seen{};
        for (int i = 0; i < end; ++i) {
            const int id = order[i];
            if (id < 0 || id >= cardCount || seen[id])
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
