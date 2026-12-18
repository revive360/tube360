#include "update/launcher_reports.hpp"
#include <iostream>

int main(int argc,char** argv) {
    if(argc!=2)return 2;
    std::cout<<updates::reports::make(std::string(argv[1])+"/")<<'\n';
}
