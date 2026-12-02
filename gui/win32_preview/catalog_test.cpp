#include "material_catalog.hpp"
#include <iostream>
#include <sstream>
#include <stdexcept>

int main(int argc,char** argv) {
    const std::string record="        1"+std::string("Sample material")+std::string(15,' ')+"ignored";
    std::istringstream fixture("* comment\r\n"+record+"\r\n+       2    continued name\r\n\n"+record+"\n");
    const auto names=material_catalog::read_names(fixture);
    if(names.size()!=2 || names[0]!=L"Sample material continued name" || names[1]!=L"Sample material")
        throw std::runtime_error("Catalog fixture failed");
    for(const char* bad:{"* comment\n","+       1 continuation\n","short\n"}) {
        std::istringstream invalid(bad);
        bool rejected=false;
        try { (void)material_catalog::read_names(invalid); }
        catch(const std::runtime_error&) { rejected=true; }
        if(!rejected) throw std::runtime_error("Invalid fixture accepted");
    }
    if(argc>1) {
        const auto actual=material_catalog::read_file(argv[1]);
        std::cout<<actual.size()<<" catalog records\n";
        if(actual.empty()) return 1;
    }
    std::cout<<"Catalog tests passed\n";
}
