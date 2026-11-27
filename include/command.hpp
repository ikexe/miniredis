
#ifndef COMMAND_HPP
#define COMMAND_HPP

#include <string>
#include "store.hpp"

std::string processCommand(Store& db, const std::string& input);

#endif
