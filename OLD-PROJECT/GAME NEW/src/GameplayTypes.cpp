#include "GameplayTypes.hpp"

const char* ElementName(ElementId element)
{
    switch (element) {
    case ElementId::Neutral:
        return "Neutral";
    case ElementId::Metal:
        return "Metal";
    case ElementId::Wood:
        return "Wood";
    case ElementId::Water:
        return "Water";
    case ElementId::Fire:
        return "Fire";
    case ElementId::Earth:
        return "Earth";
    case ElementId::Wind:
        return "Wind";
    case ElementId::Thunder:
        return "Thunder";
    case ElementId::Ice:
        return "Ice";
    case ElementId::Light:
        return "Light";
    case ElementId::Dark:
        return "Dark";
    case ElementId::Count:
        break;
    }
    return "Unknown";
}
