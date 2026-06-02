#include <chrono>
#include <csignal>
#include <cstdlib>
#include <iostream>
#include <random>
#include <string>
#include <thread>
#include <termios.h>
#include <unistd.h>
#include <vector>

namespace {

    constexpr int kScreenWidth = 40;
    constexpr int kScreenHeight = 22;
    constexpr int kMinRoadWidth = 10;
    constexpr int kMaxRoadWidth = 24;
    constexpr int kStartRoadWidth = 18;

    termios g_originalTerminal{};
    bool g_terminalChanged = false;

    struct RoadRow {
        int leftWall;
        int rightWall;
    };

    void restoreTerminal() {
        if (g_terminalChanged) {
            tcsetattr(STDIN_FILENO, TCSANOW, &g_originalTerminal);
            std::cout << "\033[?25h\033[0m" << std::flush;
            g_terminalChanged = false;
        }
    }

    void handleSignal(int) {
        restoreTerminal();
        std::exit(1);
    }

    void setupTerminal() {
        tcgetattr(STDIN_FILENO, &g_originalTerminal);
        termios raw = g_originalTerminal;
        raw.c_lflag &= static_cast<unsigned>(~(ICANON | ECHO));
        raw.c_cc[VMIN] = 0;
        raw.c_cc[VTIME] = 0;
        tcsetattr(STDIN_FILENO, TCSANOW, &raw);
        g_terminalChanged = true;

        std::signal(SIGINT, handleSignal);
        std::atexit(restoreTerminal);
        std::cout << "\033[?25l";
    }

    RoadRow makeRoadRow(int center, int width) {
        int left = center - width / 2;
        int right = center + width / 2;

        if (left < 1) {
            right += 1 - left;
            left = 1;
        }
        if (right > kScreenWidth - 2) {
            left -= right - (kScreenWidth - 2);
            right = kScreenWidth - 2;
        }

        return {left, right};
    }

    bool readInput(int& direction, bool& quit) {
        char c = 0;
        bool gotInput = false;

        while (read(STDIN_FILENO, &c, 1) == 1) {
            gotInput = true;

            if (c == 'q' || c == 'Q') {
                quit = true;
            } else if (c == 'a' || c == 'A') {
                direction = -1;
            } else if (c == 'd' || c == 'D') {
                direction = 1;
            } else if (c == '\033') {
                char seq[2] = {};
                if (read(STDIN_FILENO, &seq[0], 1) == 1 && read(STDIN_FILENO, &seq[1], 1) == 1) {
                    if (seq[0] == '[' && seq[1] == 'D') {
                        direction = -1;
                    } else if (seq[0] == '[' && seq[1] == 'C') {
                        direction = 1;
                    }
                }
            }
        }

        return gotInput;
    }

    void draw(const std::vector<RoadRow>& road, int carX, int score, int speedMs) {
        std::string frame;
        frame.reserve((kScreenWidth + 1) * (kScreenHeight + 5));

        frame += "\033[H";
        frame += "Console Car Race  Score: " + std::to_string(score);
        frame += "  Speed: " + std::to_string(1000 / speedMs) + "\n";
        frame += "Move: A/D or arrows   Quit: Q\n";

        for (int y = 0; y < kScreenHeight; ++y) {
            std::string line(kScreenWidth, ' ');
            line[road[y].leftWall] = '|';
            line[road[y].rightWall] = '|';

            if (y == kScreenHeight - 3) {
                line[carX] = '#';
            }

            frame += line;
            frame += '\n';
        }

        std::cout << frame << std::flush;
    }

    bool carCrashed(const RoadRow& row, int carX) {
        return carX <= row.leftWall || carX >= row.rightWall;
    }

} // namespace

int main() {
    setupTerminal();
    std::cout << "\033[2J\033[H";

    std::random_device rd;
    std::mt19937 rng(rd());
    std::uniform_int_distribution<int> turnChance(0, 99);

    int roadCenter = kScreenWidth / 2;
    int roadWidth = kStartRoadWidth;
    int roadDirection = 0;
    int carX = kScreenWidth / 2;
    int score = 0;
    int speedMs = 110;
    bool quit = false;

    std::vector<RoadRow> road(kScreenHeight, makeRoadRow(roadCenter, roadWidth));

    while (!quit) {
        int inputDirection = 0;
        readInput(inputDirection, quit);
        carX += inputDirection;

        if (carX < 0) {
            carX = 0;
        } else if (carX >= kScreenWidth) {
            carX = kScreenWidth - 1;
        }

        if (turnChance(rng) < 30) {
            std::uniform_int_distribution<int> directionPick(-1, 1);
            roadDirection = directionPick(rng);
        }

        roadCenter += roadDirection;

        if (turnChance(rng) < 18) {
            std::uniform_int_distribution<int> widthChange(-2, 2);
            roadWidth += widthChange(rng);
            if (roadWidth < kMinRoadWidth) {
                roadWidth = kMinRoadWidth;
            } else if (roadWidth > kMaxRoadWidth) {
                roadWidth = kMaxRoadWidth;
            }
        }

        int minCenter = 1 + roadWidth / 2;
        int maxCenter = kScreenWidth - 2 - roadWidth / 2;
        if (roadCenter < minCenter) {
            roadCenter = minCenter;
            roadDirection = 1;
        } else if (roadCenter > maxCenter) {
            roadCenter = maxCenter;
            roadDirection = -1;
        }

        road.insert(road.begin(), makeRoadRow(roadCenter, roadWidth));
        road.pop_back();

        const int carRow = kScreenHeight - 3;
        if (carCrashed(road[carRow], carX)) {
            draw(road, carX, score, speedMs);
            break;
        }

        draw(road, carX, score, speedMs);
        ++score;

        if (score % 80 == 0 && speedMs > 45) {
            speedMs -= 5;
        }

        std::this_thread::sleep_for(std::chrono::milliseconds(speedMs));
    }

restoreTerminal();
std::cout << "\nGame over. Final score: " << score << "\n";

return 0;
}