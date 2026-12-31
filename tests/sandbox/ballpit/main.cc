//
//  main.cc
//  ballpit
//
//  Created by Morgan Davis on 12/27/26.
//  Copyright © 2026 Morgan K Davis. All rights reserved.
//

#include <memory>

#include "a3d/Application.h"
#include "App.h"

int main(int argc, char* argv[]) {
    return a3d::Application::Run(std::make_unique<sandbox::ballpit::App>(argc, argv));
}
