#pragma once
// Debug drawing: draws the PHYSICS state (not the sprites) of one board.
//   - box walls and floor (gray), game-over line (red)
//   - each alive fruit: circle with its current radius in its tier color
//   - rotation line from the center (shows rolling)
//   - velocity line from the center (pos - prevPos, scaled up so it is visible)
//   - fruit id at the center
// Everything is drawn in world units through boardView(); nothing is converted to pixels by hand.

#include <SFML/Graphics.hpp>
#include "physics/PhysicsWorld.hpp"

namespace debug
{
    struct DebugDrawOptions
    {
        bool  showIds        = true;
        bool  showRotation   = true;
        bool  showVelocity   = true;
        float velocityScale  = 20.f;   // the line is (pos - prevPos) * velocityScale world units long
    };

    // View that shows the 400 x 560 box plus the margins from Config (boxViewWidth x boxViewHeight).
    // 'viewport' is the part of the window to use, in 0..1 fractions
    // (left half = {{0.f, 0.f}, {0.5f, 1.f}}). Its aspect ratio should be 560/630 = 0.889 of the window.
    sf::View boardView(const sf::FloatRect& viewport);

    // Draws the world on 'target' using the view that is currently set on it.
    // 'font' may be nullptr: then ids are not drawn.
    void drawWorld(sf::RenderTarget& target, const PhysicsWorld& world,
                    const sf::Font* font, const DebugDrawOptions& options = {});
}
