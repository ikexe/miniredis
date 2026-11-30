
#ifndef COMMAND_HPP
#define COMMAND_HPP

#include <string>
#include "store.hpp"
#include <vector>

std::string processCommand(Store& db, const std::vector<std::string>& args);

#endif
