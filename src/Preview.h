#pragma once

namespace Preview {
    // Hooks PlayerCharacter::Update (vtable slot, chains like Redirect). While a raise-dead spell is charged in
    // either hand, the body it would raise glows with the configured effect shader.
    void Install();
}
