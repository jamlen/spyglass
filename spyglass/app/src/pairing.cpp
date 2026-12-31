#include "spyglass/app/pairing.h"

#include <algorithm>
#include <sstream>

#include "spyglass/websocket/digest.h"

namespace spyglass::app {

namespace {

constexpr std::size_t kHashSize = 40;

void appendHex(std::string& out, std::uint32_t bits, int digits) {
    while (digits-- > 0) out += "0123456789abcdef"[bits >> (digits * 4) & 15];
}

// SHA-1 will do: a key is 128 random bits, which can't be searched for whatever the hash.
std::string hashOf(const std::string& key) {
    std::string out;
    for (const std::uint8_t byte : websocket::sha1(key)) appendHex(out, byte, 2);
    return out;
}

}  // namespace

void Pairing::newCode(Clock::time_point now) {
    std::string digits = std::to_string(random_() % 1'000'000);
    digits.insert(0, 6 - digits.size(), '0');
    code_ = Code{.digits = std::move(digits), .until = now + kCodeLasts};
}

std::optional<std::string> Pairing::code(Clock::time_point now) const {
    return code_ && now < code_->until ? std::optional(code_->digits) : std::nullopt;
}

std::variant<std::string, Pairing::Refused> Pairing::pair(const std::string& code, Clock::time_point now) {
    const std::string askForNew = "Ask for a new code in Spyglass on your PC, then type that one here.";
    if (!this->code(now)) return Refused{"That code no longer works. " + askForNew};
    if (code != code_->digits) {
        if (--code_->triesLeft > 0) return Refused{"That isn’t the code that Spyglass shows on your PC."};
        code_.reset();
        return Refused{"That was the wrong code too many times. " + askForNew};
    }
    code_.reset();
    std::string key;
    for (int i = 0; i < 4; ++i) appendHex(key, random_(), 8);
    if (hashes_.size() == kMostDevices) hashes_.erase(hashes_.begin());
    hashes_.push_back(hashOf(key));
    return key;
}

bool Pairing::knows(const std::string& key) const {
    return std::ranges::find(hashes_, hashOf(key)) != hashes_.end();
}

std::string Pairing::kept() const {
    std::string out;
    for (const auto& hash : hashes_) out += ' ' + hash;
    return out;
}

void Pairing::restore(const std::string& kept) {
    hashes_.clear();
    std::istringstream words(kept);
    for (std::string word; words >> word && hashes_.size() < kMostDevices;)
        if (word.size() == kHashSize && word.find_first_not_of("0123456789abcdef") == std::string::npos)
            hashes_.push_back(std::move(word));
}

}  // namespace spyglass::app
