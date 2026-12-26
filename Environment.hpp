#pragma once

#include "object.hpp"
#include "token.hpp"
#include <memory>
#include "shared_ptr.hpp"
#include <optional>
#include "optional.hpp"
#include <stdexcept>
#include <string>
#include "unordered_map.hpp"
#include <utility>

struct EnvironmentFrame {
    ricc::unordered_map<ricc::String, Binding> bindings;
    const ricc::shared_ptr<EnvironmentFrame> parent;

    explicit EnvironmentFrame(ricc::shared_ptr<EnvironmentFrame> parent = nullptr)
        : parent(std::move(parent)) {}
};

class Environment {
    friend class Evaluator;

    // Environment is a handle: copies refer to the same lexical scope.
    ricc::shared_ptr<EnvironmentFrame> frame;

    explicit Environment(ricc::shared_ptr<EnvironmentFrame> parent)
        : frame(ricc::make_shared<EnvironmentFrame>(std::move(parent))) {}

public:
    Environment(Environment* parent = nullptr)
        : Environment(parent ? parent->frame : nullptr) {}

    ricc::optional<Binding> Get(const ricc::String& name) const {
        for (auto scope = frame; scope; scope = scope->parent) {
            const auto it = scope->bindings.find(name);
            if (it != scope->bindings.end()) {
                return it->second;
            }
        }
        return ricc::nullopt;
    }

    void define(const ricc::String& name, const Binding& binding) {
        const auto it = frame->bindings.find(name);
        if (it != frame->bindings.end()) {
            throw std::runtime_error("already exsits a variable with that name");
        }
        frame->bindings[name] = binding;
    }

    void Set(const ricc::String& name, const Binding& other) {
        const auto it = frame->bindings.find(name);
        if (it == frame->bindings.end()) {
            throw std::runtime_error("no variable with that name bud!!!");
        }
        if (it->second.type != other.type) {
            throw std::runtime_error("Must be matching types");
        }
        it->second.value = other.value;
    }
};
