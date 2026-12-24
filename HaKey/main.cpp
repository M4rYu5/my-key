#include <iostream>
#include <exception>
#include <cstdlib>

import KeyDispatcherFactory;

int main(int argc, char *[])
{
#if LINUX
    if (argc > 1)
    {
        std::cerr << "Usage: HaKey\n";
        return EXIT_FAILURE;
    }
#endif

    try
    {
        auto dispatcher = HaKey::MakeDefaultDispatcher();
        dispatcher.Listen();
    }
    catch (const std::exception &error)
    {
        std::cerr << error.what() << '\n';
        return EXIT_FAILURE;
    }
    return EXIT_SUCCESS;
}
