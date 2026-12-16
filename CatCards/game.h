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
    void pick(int y) {
        if (done() || choice)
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
    bool valid() const {
        if (end < 0 || end > N || pos < 0 || pos > end || (done() && choice))
            return false;
        std::array<bool, N> seen{};
        for (int i = 0; i < end; i++) {
            int j = order[i];
            if (j < 0 || j >= N || seen[j])
                return false;
            seen[j] = true;
        }
        return true;
    }
};
