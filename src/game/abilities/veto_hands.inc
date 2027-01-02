// Include after model/paint declarations; only use native compiled materials if both are supported.
#pragma once
#include <algorithm>
#include <vector>
#include <string>
#include <cstddef>
template<class M,class P> static std::vector<int> vetoHandSwap(const M& mat,const P& pins){
    int body=-1,sym=-1;for(size_t i=0;i<mat.size();++i){if(mat[i].name=="Pine.EvolutionHands")body=int(i);if(mat[i].name=="Pine.EvolutionSym")sym=int(i);}
    auto ok=[&](int i){return i>=0&&size_t(i)<pins.size()&&pins[size_t(i)].exists&&mat[size_t(i)].mode!=0;};
    if(!ok(body)||!ok(sym))return {};
    std::vector<int> out(mat.size());for(size_t i=0;i<mat.size();++i)out[i]=mat[i].name.find("Sym")!=std::string::npos?sym:body;return out;
}

