#include "game/Game.hpp"
#include "game/Board.hpp"
#include "game/Opponent.hpp"
#include "input/Controller.hpp"
#include "ai/AIController.hpp"
#include "ai/RandomAIController.hpp"
#include "ai/AIConfig.hpp"
#include "ai/Evaluator.hpp"
#include "Menu/MainMenu.hpp"
#include "core/Config.hpp"
#include <iostream>
#include <iomanip>
#include <memory>
#include <string>
#include <vector>

using namespace std;

bool parseMode(const string& modo, Opponent& opponent) {
    if (modo == "easy" || modo == "facil") {
        opponent = Opponent::Easy;
        return true;
    }

    if (modo == "medium" || modo == "medio") {
        opponent = Opponent::Medium;
        return true;
    }

    if (modo == "hard" || modo == "dificil") {
        opponent = Opponent::Hard;
        return true;
    }

    if (modo == "random") {
        opponent = Opponent::Random;
        return true;
    }

    return false;
}

unique_ptr<Controller> crearIA(Opponent op, unsigned int seed, const Board* opponent) {
    switch (op) {
    case Opponent::Easy:
        return make_unique<AIController>(
            opponent,
            difficultyFor(Difficulty::Easy),
            EvaluatorWeights{},
            seed
        );

    case Opponent::Medium:
        return make_unique<AIController>(
            opponent,
            difficultyFor(Difficulty::Medium),
            EvaluatorWeights{},
            seed
        );

    case Opponent::Hard:
        return make_unique<AIController>(
            opponent,
            difficultyFor(Difficulty::Hard),
            EvaluatorWeights{},
            seed
        );

    case Opponent::Random:
        return make_unique<RandomAIController>(seed);

    default:
        return nullptr;
    }
}

void selfplay(int partidas, Opponent p1, Opponent p2) {
    int maxTicks = 10 * 60 * cfg::tickRate;

    int wins1 = 0;
    int wins2 = 0;
    int empates = 0;

    long long totalTicks = 0;
    long long totalDrops1 = 0;
    long long totalDrops2 = 0;

    for (int i = 0; i < partidas; i++) {
        unsigned int seed = 12345 + i;

        Board board1(seed);
        Board board2(seed);

        unique_ptr<Controller> ai1 = crearIA(p1, seed + 1, &board2);
        unique_ptr<Controller> ai2 = crearIA(p2, seed + 2, &board1);

        int ticks = 0;

        while (!board1.isLost() && !board2.isLost() && ticks < maxTicks) {
            PlayerInput input1 = ai1->update(board1);
            PlayerInput input2 = ai2->update(board2);

            board1.update(input1);
            board2.update(input2);

            vector<int> basura1 = board1.takeOutgoingGarbage();
            vector<int> basura2 = board2.takeOutgoingGarbage();

            for (int tier : basura1) {
                board2.receiveGarbage(tier);
            }

            for (int tier : basura2) {
                board1.receiveGarbage(tier);
            }

            ticks++;
        }

        int drops1 = board1.heldFruitId() - 1;
        int drops2 = board2.heldFruitId() - 1;

        string resultado;

        if (!board1.isLost() && !board2.isLost()) {
            empates++;
            resultado = "Empate (limite de ticks)";
        }
        else if (board1.isLost() && board2.isLost()) {
            if (board1.score() > board2.score()) {
                wins1++;
                resultado = "Gana IA 1";
            }
            else if (board2.score() > board1.score()) {
                wins2++;
                resultado = "Gana IA 2";
            }
            else {
                empates++;
                resultado = "Empate";
            }
        }
        else if (board2.isLost()) {
            wins1++;
            resultado = "Gana IA 1";
        }
        else {
            wins2++;
            resultado = "Gana IA 2";
        }

        totalTicks += ticks;
        totalDrops1 += drops1;
        totalDrops2 += drops2;

        cout << "Partida " << i + 1 << ": " << resultado
            << " | ticks " << ticks
            << " | puntos " << board1.score()
            << " - " << board2.score()
            << " | caidas " << drops1
            << " - " << drops2 << "\n";
    }

    cout << fixed << setprecision(1);

    cout << "\nResumen (" << partidas << " partidas)\n";
    cout << "Victorias IA 1: " << wins1 << "\n";
    cout << "Victorias IA 2: " << wins2 << "\n";
    cout << "Empates: " << empates << "\n";

    cout << "Ticks promedio: "
        << double(totalTicks) / partidas << "\n";

    cout << "Ticks por caida IA 1: "
        << (totalDrops1 > 0 ? double(totalTicks) / totalDrops1 : 0.0)
        << "\n";

    cout << "Ticks por caida IA 2: "
        << (totalDrops2 > 0 ? double(totalTicks) / totalDrops2 : 0.0)
        << "\n";
}

int main(int argc, char* argv[]) {
    if (argc > 1) {
        string opcion = argv[1];

        if (opcion == "--ai" && argc == 3) {
            Opponent opponent = Opponent::Human;

            if (!parseMode(argv[2], opponent)) {
                cout << "Dificultad no reconocida\n";
                return 1;
            }

            Game juego(opponent);
            juego.run();
            return 0;
        }

        if (opcion == "--selfplay" && (argc == 3 || argc == 5)) {
            int partidas = 0;

            try {
                string cantidad = argv[2];
                size_t caracteres = 0;

                partidas = stoi(cantidad, &caracteres);

                if (caracteres != cantidad.size() || partidas <= 0) {
                    cout << "Cantidad de partidas no valida\n";
                    return 1;
                }
            }
            catch (...) {
                cout << "Cantidad de partidas no valida\n";
                return 1;
            }

            Opponent p1 = Opponent::Medium;
            Opponent p2 = Opponent::Medium;

            if (argc == 5) {
                if (!parseMode(argv[3], p1) ||
                    !parseMode(argv[4], p2)) {
                    cout << "Dificultad no reconocida\n";
                    return 1;
                }
            }

            selfplay(partidas, p1, p2);
            return 0;
        }

        cout << "Argumentos incorrectos\n";
        return 1;
    }

    bool salir = false;
    int minutosMuerteSubita = 5;        // se elige en el menu y se recuerda entre partidas

    while (!salir) {
        MainMenu menu(minutosMuerteSubita);
        int opcion = menu.run();
        minutosMuerteSubita = menu.minutosMuerteSubita();

        if (opcion == 0) {
            Game juego(Opponent::Human, minutosMuerteSubita);
            juego.run();
        }
        else if (opcion == 4) {
            Game juego(Opponent::Easy, minutosMuerteSubita);
            juego.run();
        }
        else if (opcion == 5) {
            Game juego(Opponent::Medium, minutosMuerteSubita);
            juego.run();
        }
        else if (opcion == 6) {
            Game juego(Opponent::Hard, minutosMuerteSubita);
            juego.run();
        }
        else if (opcion == 3) {
            salir = true;
        }
    }

    return 0;
}