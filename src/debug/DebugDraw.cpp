#include "debug/DebugDraw.hpp"

#include <array>
#include <cmath>
#include <string>
#include "core/Config.hpp"
#include "physics/FruitTypes.hpp"

namespace
{
    const sf::Color kBoxColor(150, 150, 160);
    const sf::Color kDangerColor(230, 60, 60);
    const sf::Color kVelocityColor(80, 200, 255);
    const sf::Color kRotationColor(255, 255, 255);

    sf::Vector2f toSf(Vec2 v) { return {v.x, v.y}; }

    void drawLine(sf::RenderTarget& target, sf::Vector2f a, sf::Vector2f b, sf::Color color)
    {
        const std::array<sf::Vertex, 2> line = {sf::Vertex{a, color}, sf::Vertex{b, color}};
        target.draw(line.data(), line.size(), sf::PrimitiveType::Lines);
    }

    sf::Color tierColor(int tier, std::uint8_t alpha)
    {
        if (tier < 0 || tier >= numTiers) return sf::Color(255, 0, 255, alpha);   // magenta = bad tier
        const FruitType& t = fruitTypes[static_cast<std::size_t>(tier)];
        return sf::Color(t.r, t.g, t.b, alpha);
    }

    // The radius the physics uses right now: currentRadius while growing, the tier radius otherwise.
    float radiusOf(const Fruit& f)
    {
        if (f.currentRadius > 0.f) return f.currentRadius;
        if (f.tier >= 0 && f.tier < numTiers) return fruitTypes[static_cast<std::size_t>(f.tier)].radius;
        return 10.f;
    }
}

namespace debug
{
    sf::View boardView(const sf::FloatRect& viewport)
    {
        // Box is x 0..400, y 0..560 (y down). Center the box horizontally and keep the extra
        // height of boxViewHeight above it for the held fruit and the cloud, with 10 units under the floor.
        const sf::Vector2f size(cfg::boxViewWidth, cfg::boxViewHeight);
        const sf::Vector2f center(cfg::leftWall + cfg::boxWidth / 2.f, cfg::floorY + 10.f - cfg::boxViewHeight / 2.f);
        sf::View view(center, size);
        view.setViewport(viewport);
        return view;
    }

    void drawWorld(sf::RenderTarget& target, const PhysicsWorld& world, const sf::Font* font, const DebugDrawOptions& options)
    {
        // --- Box: walls, floor, game-over line ---
        const float top = cfg::floorY - cfg::boxViewHeight;   // walls go all the way up, like the original
        drawLine(target, {cfg::leftWall, top}, {cfg::leftWall, cfg::floorY}, kBoxColor);
        drawLine(target, {cfg::rightWall, top}, {cfg::rightWall, cfg::floorY}, kBoxColor);
        drawLine(target, {cfg::leftWall, cfg::floorY}, {cfg::rightWall, cfg::floorY}, kBoxColor);
        drawLine(target, {cfg::leftWall, cfg::dangerLineY}, {cfg::rightWall, cfg::dangerLineY}, kDangerColor);

        // --- Fruits ---
        sf::CircleShape circle;
        circle.setPointCount(40);
        circle.setOutlineThickness(-1.2f);   // negative: drawn inside, so the edge is the true radius

        for (const Fruit& f : world.fruits()) {
            if (!f.alive) continue;

            const float r = radiusOf(f);
            const sf::Vector2f c = toSf(f.pos);

            circle.setRadius(r);
            circle.setOrigin({r, r});
            circle.setPosition(c);
            circle.setFillColor(tierColor(f.tier, 70));
            circle.setOutlineColor(tierColor(f.tier, 255));
            target.draw(circle);

            if (options.showRotation) {
                // angle is in radians; y points down, so a growing angle turns clockwise on screen.
                const Vec2 dir{std::cos(f.angle), std::sin(f.angle)};
                drawLine(target, c, toSf(f.pos + dir * r), kRotationColor);
            }

            if (options.showVelocity) {
                const Vec2 v = (f.pos - f.prevPos) * options.velocityScale;
                drawLine(target, c, toSf(f.pos + v), kVelocityColor);
            }

            if (options.showIds && font != nullptr) {
                sf::Text id(*font, std::to_string(f.id), 12);
                const sf::FloatRect b = id.getLocalBounds();
                id.setOrigin(b.position + b.size / 2.f);
                id.setPosition(c);
                id.setFillColor(sf::Color::White);
                id.setOutlineColor(sf::Color::Black);
                id.setOutlineThickness(1.f);
                target.draw(id);
            }
        }
    }
}
