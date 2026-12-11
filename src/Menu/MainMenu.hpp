#pragma once
#include <SFML/Graphics.hpp>

class MainMenu {
private:
    sf::RenderWindow window_;
    sf::Font font_;

    int selected_ = 0;
    int difficultySelected_ = 0;
    int screen_ = 0;

    bool fontLoaded_ = false;

    void drawBackground();
    void draw();
    void drawControls();
    void drawDifficulty();

public:
    MainMenu();
    int run();
};