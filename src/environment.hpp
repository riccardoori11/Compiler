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

    // Looks through this scope, then its parents. nullptr if the name is unknown.
    Binding* Find(const ricc::String& name) const {
        for (auto* scope = frame.get(); scope; scope = scope->parent.get()) {
            const auto it = scope->bindings.find(name);
            if (it != scope->bindings.end()) {
                return &it->second;
            }
        }
        return nullptr;
    }

    ricc::optional<Binding> Get(const ricc::String& name) const {
        if (const auto* binding = Find(name)) {
            return *binding;
        }
        return ricc::nullopt;
    }

    void define(const ricc::String& name, const Binding& binding) {
        if (frame->bindings.contains(name)) {
            throw std::runtime_error(std::string("'") + name.c_str() + "' already exists in this scope");
        }
        frame->bindings[name] = binding;
    }

    // Changes an existing variable, wherever it was declared.
    void Set(const ricc::String& name, const Binding& other) {
        auto* binding = Find(name);
        if (!binding) {
            throw std::runtime_error(std::string("could not find name '") + name.c_str() + "'");
        }
        if (binding->type != other.type) {
            throw std::runtime_error("Type mismatch: a variable keeps the type it was declared with");
        }
        binding->value = other.value;
    }
};
