#pragma once
#include "MapArt.h"
#include "ReportLayout.h"
#include <functional>

namespace firstdawn {
enum class ReportPage { Closed, Power, Score, Science, Intelligence, Dossier, Spaceships };
std::vector<int> intelligenceOwners(const Game&);
void paintCampaignReport(ReportPage,const Game&,const ReplayStyle&,const scrp::Localization&,
                         scrp::Gfx&,const MapArt*,const Visuals&,const std::function<void(int,int)>& scienceFace,int dossierOwner=-1);
SDL_Color diagnosticPalette(unsigned index);
}
