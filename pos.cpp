#include "pos.h"

const char* posName(Pos p) {
    switch (p) {
        case Pos::DET:   return "DET";
        case Pos::ADJ:   return "ADJ";
        case Pos::NOUN:  return "NOUN";
        case Pos::VERB:  return "VERB";
        case Pos::ADV:   return "ADV";
        case Pos::PREP:  return "PREP";
        case Pos::PRON:  return "PRON";
        case Pos::CONJ:  return "CONJ";
        case Pos::AUX:   return "AUX";
        case Pos::NUM:   return "NUM";
        case Pos::PART:  return "PART";
        case Pos::PUNCT: return "PUNCT";
        default:         return "UNK";
    }
}

bool isContentWord(Pos p) {
    return p == Pos::NOUN || p == Pos::VERB || p == Pos::ADJ || p == Pos::ADV;
}
