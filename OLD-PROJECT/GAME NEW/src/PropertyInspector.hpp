#pragma once

#include <cstddef>
#include <cstdint>
#include <vector>

// Reusable property model for tool panels. Properties point at live values
// owned by the front end; the inspector only reads and edits them. The owner
// must keep every target alive for the inspector's lifetime.
enum class PropertyType : std::uint8_t {
    Float = 0,
    Int,
    Bool,
    Count
};

struct Property {
    const char* group = "";
    const char* name = "";
    PropertyType type = PropertyType::Float;
    void* target = nullptr;
    float minimum = 0.0f;
    float maximum = 0.0f;
    float step = 0.01f;
    float defaultValue = 0.0f;
};

class PropertyInspector {
public:
    void AddFloat(const char* group,
                  const char* name,
                  float* target,
                  float minimum,
                  float maximum,
                  float step);

    void AddInt(const char* group,
                const char* name,
                int* target,
                int minimum,
                int maximum,
                int step);

    void AddBool(const char* group, const char* name, bool* target);

    std::size_t Count() const;
    const Property& At(std::size_t index) const;
    const Property& Selected() const;
    std::size_t SelectedIndex() const;

    void MoveSelection(int delta);
    void AdjustSelection(int direction, bool fine);
    void ResetSelection();

    float ValueAsFloat(std::size_t index) const;
    int ValueAsInt(std::size_t index) const;
    bool ValueAsBool(std::size_t index) const;

private:
    std::vector<Property> properties_;
    std::size_t selected_ = 0;
};
