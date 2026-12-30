//  main.cc
//  wave

#include <memory>

#include "a3d/Application.h"
#include "App.h"

int main(int argc, char* argv[]) {
    return a3d::Application::Run(std::make_unique<sandbox::wave::App>(argc, argv));
}
