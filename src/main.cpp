#include "game/Game.hpp"
#include "game/Board.hpp"
#include "ai/RandomAIController.hpp"
#include <iostream>
#include <string>
#include <vector>

void selfplay(int partidas) {
    for (int i = 0; i < partidas; i++) {
        unsigned int seed = 12345 + i;

        Board board1(seed);
        Board board2(seed);

        RandomAIController ai1(seed + 1);
        RandomAIController ai2(seed + 2);

        while (!board1.isLost() && !board2.isLost()) {
            PlayerInput input1 = ai1.update(board1);
            PlayerInput input2 = ai2.update(board2);

            board1.update(input1);
            board2.update(input2);

            std::vector<int> basura1 = board1.takeOutgoingGarbage();
            std::vector<int> basura2 = board2.takeOutgoingGarbage();

            for (int tier : basura1) {
                board2.receiveGarbage(tier);
            }

            for (int tier : basura2) {
                board1.receiveGarbage(tier);
            }
        }

        std::cout << "Partida " << i + 1 << " terminada\n";
    }
}

int main(int argc, char* argv[])
{
    bool randomAI = false;

    if (argc == 3) {
        std::string opcion = argv[1];
        std::string modo = argv[2];

        if (opcion == "--ai" && modo == "random") {
            randomAI = true;
        }
        else if (opcion == "--selfplay") {
            int partidas = 0;

            try {
                size_t caracteres = 0;
                partidas = std::stoi(modo, &caracteres);

                if (caracteres != modo.size() || partidas <= 0) {
                    std::cout << "Cantidad de partidas no valida\n";
                    return 1;
                }
            }
            catch (...) {
                std::cout << "Cantidad de partidas no valida\n";
                return 1;
            }

            selfplay(partidas);
            return 0;
        }
        else {
            std::cout << "Opcion no reconocida\n";
            return 1;
        }
    }
    else if (argc != 1) {
        std::cout << "Argumentos incorrectos\n";
        return 1;
    }

    Game juego(randomAI);
    juego.run();

    return 0;
}