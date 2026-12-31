// The phones and tablets that Spyglass knows (ADR 0024 rules 3 and 4).
#include <doctest/doctest.h>

#include "spyglass/app/pairing.h"

using namespace spyglass;
using app::Pairing;
using namespace std::chrono_literals;

namespace {

const Pairing::Clock::time_point kStart{};

// 42, 43 and so on, so that its first code is 000042.
Pairing pairing() {
    return Pairing([next = 42U]() mutable { return next++; });
}

bool refused(const std::variant<std::string, Pairing::Refused>& answer) {
    return std::holds_alternative<Pairing::Refused>(answer);
}

}  // namespace

TEST_CASE("a code pairs one device, whose key is known from then on") {
    Pairing p = pairing();
    CHECK(refused(p.pair("000042", kStart)));
    p.newCode(kStart);
    CHECK(p.code(kStart) == "000042");
    const auto key = std::get<std::string>(p.pair("000042", kStart));
    CHECK(key == "0000002b0000002c0000002d0000002e");
    CHECK(p.knows(key));
    CHECK_FALSE(p.knows("0000002b0000002c0000002d0000002f"));
    CHECK_FALSE(p.code(kStart));
    CHECK(refused(p.pair("000042", kStart)));
}

TEST_CASE("a code works for ten minutes") {
    Pairing p = pairing();
    p.newCode(kStart);
    CHECK(p.code(kStart + Pairing::kCodeLasts - 1s));
    CHECK_FALSE(p.code(kStart + Pairing::kCodeLasts));
    CHECK(refused(p.pair("000042", kStart + Pairing::kCodeLasts)));
}

TEST_CASE("a code is void after five wrong tries") {
    Pairing p = pairing();
    p.newCode(kStart);
    for (int i = 0; i < Pairing::kMostTries; ++i) {
        CHECK(p.code(kStart));
        CHECK(refused(p.pair("999999", kStart)));
    }
    CHECK(refused(p.pair("000042", kStart)));
}

TEST_CASE("the devices are kept between runs as hashes, not keys, until forgotten") {
    Pairing p = pairing();
    p.newCode(kStart);
    const auto key = std::get<std::string>(p.pair("000042", kStart));
    CHECK(p.kept().size() == 41);
    CHECK(p.kept().find(key) == std::string::npos);
    Pairing next = pairing();
    next.restore(p.kept() + " nonsense");
    CHECK(next.knows(key));
    CHECK(next.devices() == 1);
    next.forget();
    CHECK_FALSE(next.knows(key));
}

TEST_CASE("one device too many has the oldest forgotten") {
    Pairing p = pairing();
    std::string first;
    for (std::size_t i = 0; i <= Pairing::kMostDevices; ++i) {
        p.newCode(kStart);
        const auto key = std::get<std::string>(p.pair(*p.code(kStart), kStart));
        if (i == 0) first = key;
    }
    CHECK(p.devices() == Pairing::kMostDevices);
    CHECK_FALSE(p.knows(first));
}
