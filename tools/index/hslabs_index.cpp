// hslabs-index <libHs.App.Android.so> <names.tsv>
// Writes the name index of a copy of the game's library, as the runtime makes it at start when given no index file
// (BuildIndex), and prints how many lines of each kind it holds. The index is made from the game: keep it with the
// game's files, never publish it.
#include <hslabs/unstable/game.hpp>

#include <exception>
#include <fstream>
#include <iostream>
#include <map>
#include <sstream>
#include <stdexcept>
#include <string>

int main(int argc, char **argv) {
    if (argc != 3) {
        std::cerr << "usage: hslabs-index <libHs.App.Android.so> <names.tsv>" << std::endl;
        return 2;
    }
    try {
        std::string text = hslabs::unstable::game::BuildIndex(argv[1]);
        std::ofstream out(argv[2]);
        out << text;
        if (!out) throw std::runtime_error(std::string("could not write ") + argv[2]);
        std::map<char, int> counts;
        std::istringstream lines(text);
        for (std::string line; std::getline(lines, line);) {
            if (!line.empty() && line[0] != '#') counts[line[0]]++;
        }
        std::cout << argv[2];
        for (const auto &[kind, count] : counts) std::cout << " " << kind << " " << count;
        std::cout << std::endl;
        return 0;
    } catch (const std::exception &failure) {
        std::cerr << failure.what() << std::endl;
        return 1;
    }
}
