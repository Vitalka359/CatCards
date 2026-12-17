#pragma once
#include "session.h"
class SessionStore {
    int active = -1;
    bool writable = true;
    std::uint64_t generation = 0;
    session::Bytes previous;
    bool warned = false;

  public:
    void load(State &target);
    bool save(const State &state);
};
