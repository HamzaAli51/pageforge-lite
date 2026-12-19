#pragma once
#include "policy.h"
#include <fstream>
#include <sstream>
#include <string>
#include <vector>

struct Access
{
    PageId page;
    bool write;
};

inline bool ReadTrace(const std::string& path, std::vector<Access>& out)
{
    std::ifstream in(path);
    if (!in) return false;

    std:: string line;
    while(std::getline(in,line))
    {
        if(line.empty() || line[0] == '#') continue;

        std::istringstream ss(line);
        PageId page;
        char rw;
        if(ss >> page >> rw)
        {
            out.push_back({page,rw  == 'W'});
        }
    }
    return true;
}


