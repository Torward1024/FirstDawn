#pragma once
#include "InformationReports.h"
#include "MapArt.h"
#include "ReportLayout.h"
#include <functional>

namespace firstdawn {

std::vector<int> intelligenceOwners(const Game&);
void paintCampaignReport(ReportPage,const Game&,const ReplayStyle&,const scrp::Localization&,
                         scrp::Gfx&,const MapArt*,const Visuals&,const std::function<void(int,int,const std::string&)>& face,const scrp::JsonValue& binding,int sheet=0,int dossierOwner=-1);
int reportPageCount(ReportPage,const Game&);
SDL_Color diagnosticPalette(unsigned index);
}
