#include "game/Game.hpp"
#include "game/Board.hpp"
#include "game/Opponent.hpp"
#include "input/Controller.hpp"
#include "ai/AIController.hpp"
#include "ai/RandomAIController.hpp"
#include <iostream>
#include <string>
#include <vector>

bool parseMode(const std::string& modo, Opponent& opponent){
    if(modo == "easy") {opponent = Opponent::Easy; return true;}
    if(modo == "medium") {opponent = Opponent::Medium; return true;}
    if(modo == "hard") {opponent = Opponent::Hard; return true;}
    return false;
}

std::unique_ptr<Controller> makeController_(Opponent op, unsigned int seed){
    switch (op)
    {
    case Opponent::Easy:
        return std::make_unique<AIController>(difficultyFor(Difficulty::Easy), EvaluatorWeights{}, seed + 2);
    case Opponent::Medium:
        return std::make_unique<AIController>(difficultyFor(Difficulty::Medium), EvaluatorWeights{}, seed + 2);
    case Opponent::Hard:
        return std::make_unique<AIController>(difficultyFor(Difficulty::Hard), EvaluatorWeights{}, seed + 2);
    default:
        return nullptr;
    }
}

void selfplay(int partidas, Opponent p1, Opponent p2) {
    const int maxTicks = 10 * 60 * cfg::tickRate;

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

        std::unique_ptr<Controller> ai1 = makeController_(p1, seed + 1);
        std::unique_ptr<Controller> ai2 = makeController_(p2, seed + 2);

        int ticks = 0;

        while (!board1.isLost() && !board2.isLost() && ticks < maxTicks) {
            PlayerInput input1 = ai1->update(board1);
            PlayerInput input2 = ai2->update(board2);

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

            ticks++;
        }

        int drops1 = board1.heldFruitId() - 1;
        int drops2 = board2.heldFruitId() - 1;

        std::string resultado;
        if (!board1.isLost() && !board2.isLost()) {
            empates++;
            resultado = "empate (tope de ticks)";
        }
        else if (board1.isLost() && board2.isLost()) {
            if (board1.score() > board2.score())      { wins1++;   resultado = "gana P1 (puntos)"; }
            else if (board2.score() > board1.score()) { wins2++;   resultado = "gana P2 (puntos)"; }
            else                                      { empates++; resultado = "empate"; }
        }
        else if (board2.isLost()) {
            wins1++;
            resultado = "gana P1";
        }
        else {
            wins2++;
            resultado = "gana P2";
        }

        totalTicks += ticks;
        totalDrops1 += drops1;
        totalDrops2 += drops2;

        std::cout << "Partida " << i + 1 << ": " << resultado<< " | ticks " << ticks
                << " | puntos " << board1.score() << " - " << board2.score()
                << " | caidas " << drops1 << " - " << drops2 << "\n";
    }

    std::cout << std::fixed << std::setprecision(1)<< "\nResumen (" << partidas << " partidas): P1 " << wins1
            << " | P2 " << wins2 << " | empates " << empates << "\n"
            << "Ticks promedio por partida: " << double(totalTicks) / partidas << "\n"
            << "Ticks por caida: P1 " << (totalDrops1 > 0 ? double(totalTicks) / totalDrops1 : 0.0)
            << " | P2 " << (totalDrops2 > 0 ? double(totalTicks) / totalDrops2 : 0.0) << "\n";
}

int main(int argc, char* argv[]) {
    Opponent opponent = Opponent::Human;

    if (argc >= 3 && argc <= 5) {
        std::string opcion = argv[1];

        if (opcion == "--ai") {
            std::string modo = argv[2];
            parseMode(modo, opponent);
        }
        else if (opcion == "--selfplay") {
            int games = std::stoi(argv[2]);
            Opponent a = Opponent::Medium, b = Opponent::Medium;
            if(parseMode(argv[3], a)) std::cout<<std::endl<<"WRONG MODE: HUMAN"<<std::endl;
            if(parseMode(argv[4], b)) std::cout<<std::endl<<"WRONG MODE: HUMAN"<<std::endl;

            selfplay(games, a, b);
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

    Game juego(opponent);
    juego.run();

    return 0;
}
