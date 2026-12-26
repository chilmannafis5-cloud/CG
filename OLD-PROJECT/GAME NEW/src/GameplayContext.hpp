#pragma once

#include <cstddef>
#include <deque>
#include <string>

#include "CharacterContext.hpp"

// Session-level owner of gameplay context data. It owns every registered
// character and the identity of the locally controlled one. Systems receive
// references from here; they never own or replace the container.
class GameplayContext {
public:
    explicit GameplayContext(CharacterId playerId = 1);

    // Returns the existing context when the id is already registered.
    CharacterContext& AddCharacter(CharacterId id, std::string name);
    CharacterContext* Find(CharacterId id);
    const CharacterContext* Find(CharacterId id) const;

    // The player character cannot be removed.
    bool RemoveCharacter(CharacterId id);
    bool SetPlayerCharacter(CharacterId id);

    CharacterId PlayerCharacterId() const;
    CharacterContext& Player();
    const CharacterContext& Player() const;

    std::size_t CharacterCount() const;
    const std::deque<CharacterContext>& Characters() const;

private:
    std::deque<CharacterContext> characters_;
    CharacterId playerId_ = kInvalidGameplayId;
};

// Development fixture: fills the player context with representative data so
// every UI panel and the developer inspector can be exercised before the real
// gameplay systems exist. This is sample content, not gameplay logic.
void SeedDevelopmentCharacter(GameplayContext& context);
