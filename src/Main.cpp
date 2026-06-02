#include "ParticleLife/App.hpp"

#include <filesystem>
#include <iostream>
#include <stdexcept>

// prvni argument muze byt root slozka, jinak se pouzije aktualni adresar
int main(int argc, char **argv)
{
    try
    {
        std::filesystem::path root = std::filesystem::current_path();
        if (argc > 1)
        {
            root = argv[1];
        }
        pl::App app(root);
        app.run();
        return 0;
    }
    catch (const std::exception &e)
    {
        fprintf(stderr, "chyba: %s\n", e.what());
        return 1;
    }
}