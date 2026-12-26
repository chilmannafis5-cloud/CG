#include "PropertyInspector.hpp"

#include <cmath>

namespace {

float ClampFloat(float value, float minimum, float maximum)
{
    return value < minimum ? minimum : (value > maximum ? maximum : value);
}

int ClampInt(int value, int minimum, int maximum)
{
    return value < minimum ? minimum : (value > maximum ? maximum : value);
}

} // namespace

void PropertyInspector::AddFloat(const char* group,
                                 const char* name,
                                 float* target,
                                 float minimum,
                                 float maximum,
                                 float step)
{
    if (target == nullptr) {
        return;
    }
    Property property;
    property.group = group;
    property.name = name;
    property.type = PropertyType::Float;
    property.target = target;
    property.minimum = minimum;
    property.maximum = maximum;
    property.step = step;
    property.defaultValue = *target;
    properties_.push_back(property);
}

void PropertyInspector::AddInt(const char* group,
                               const char* name,
                               int* target,
                               int minimum,
                               int maximum,
                               int step)
{
    if (target == nullptr) {
        return;
    }
    Property property;
    property.group = group;
    property.name = name;
    property.type = PropertyType::Int;
    property.target = target;
    property.minimum = static_cast<float>(minimum);
    property.maximum = static_cast<float>(maximum);
    property.step = static_cast<float>(step > 0 ? step : 1);
    property.defaultValue = static_cast<float>(*target);
    properties_.push_back(property);
}

void PropertyInspector::AddBool(const char* group, const char* name, bool* target)
{
    if (target == nullptr) {
        return;
    }
    Property property;
    property.group = group;
    property.name = name;
    property.type = PropertyType::Bool;
    property.target = target;
    property.defaultValue = *target ? 1.0f : 0.0f;
    properties_.push_back(property);
}

std::size_t PropertyInspector::Count() const
{
    return properties_.size();
}

const Property& PropertyInspector::At(std::size_t index) const
{
    return properties_[index];
}

const Property& PropertyInspector::Selected() const
{
    return properties_[selected_];
}

std::size_t PropertyInspector::SelectedIndex() const
{
    return selected_;
}

void PropertyInspector::MoveSelection(int delta)
{
    if (properties_.empty()) {
        return;
    }
    const int count = static_cast<int>(properties_.size());
    int next = static_cast<int>(selected_) + delta;
    next %= count;
    if (next < 0) {
        next += count;
    }
    selected_ = static_cast<std::size_t>(next);
}

void PropertyInspector::AdjustSelection(int direction, bool fine)
{
    if (properties_.empty()) {
        return;
    }

    Property& property = properties_[selected_];
    switch (property.type) {
    case PropertyType::Float: {
        float* value = static_cast<float*>(property.target);
        const float scale = fine ? 0.25f : 1.0f;
        *value = ClampFloat(*value + static_cast<float>(direction) * property.step * scale,
                            property.minimum,
                            property.maximum);
        break;
    }
    case PropertyType::Int: {
        int* value = static_cast<int*>(property.target);
        const int step = static_cast<int>(property.step) > 0 ? static_cast<int>(property.step) : 1;
        *value = ClampInt(*value + direction * step,
                          static_cast<int>(property.minimum),
                          static_cast<int>(property.maximum));
        break;
    }
    case PropertyType::Bool: {
        bool* value = static_cast<bool*>(property.target);
        *value = !*value;
        break;
    }
    case PropertyType::Count:
        break;
    }
}

void PropertyInspector::ResetSelection()
{
    if (properties_.empty()) {
        return;
    }

    Property& property = properties_[selected_];
    switch (property.type) {
    case PropertyType::Float:
        *static_cast<float*>(property.target) = property.defaultValue;
        break;
    case PropertyType::Int:
        *static_cast<int*>(property.target) = static_cast<int>(std::lround(property.defaultValue));
        break;
    case PropertyType::Bool:
        *static_cast<bool*>(property.target) = property.defaultValue > 0.5f;
        break;
    case PropertyType::Count:
        break;
    }
}

float PropertyInspector::ValueAsFloat(std::size_t index) const
{
    const Property& property = properties_[index];
    return property.type == PropertyType::Float ? *static_cast<const float*>(property.target) : 0.0f;
}

int PropertyInspector::ValueAsInt(std::size_t index) const
{
    const Property& property = properties_[index];
    return property.type == PropertyType::Int ? *static_cast<const int*>(property.target) : 0;
}

bool PropertyInspector::ValueAsBool(std::size_t index) const
{
    const Property& property = properties_[index];
    return property.type == PropertyType::Bool ? *static_cast<const bool*>(property.target) : false;
}
