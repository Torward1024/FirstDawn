#define SDL_MAIN_HANDLED
#include "game/MapView.h"
#include "game/UnitView.h"
#include "game/CityScreen.h"
#include "scrp/Gfx.h"
#include <SDL.h>
#include <iostream>
#include <stdexcept>

int main() {
    SDL_SetMainReady();
    SDL_Window* window=nullptr; SDL_Renderer* renderer=nullptr;
    try {
        if (SDL_Init(SDL_INIT_VIDEO)!=0) throw std::runtime_error(SDL_GetError());
        window=SDL_CreateWindow("Input regression",0,0,960,600,SDL_WINDOW_HIDDEN|SDL_WINDOW_RESIZABLE);
        if (!window) throw std::runtime_error(SDL_GetError());
        renderer=SDL_CreateRenderer(window,-1,SDL_RENDERER_SOFTWARE);
        if (!renderer) throw std::runtime_error(SDL_GetError());
        scrp::Gfx gfx;
        if (!gfx.init(renderer,320,200)) throw std::runtime_error(SDL_GetError());
        firstdawn::MapView view{320,200,80,16,16,16,50,80,50,true};view.center(16,25);
        int checks=0;
        auto check=[&](bool condition,const char* message) {
            ++checks;
            if (!condition) throw std::runtime_error(message);
        };
        firstdawn::Unit enemy;enemy.id=1;enemy.owner=1;enemy.moves=3;
        firstdawn::Unit own;own.id=2;own.moves=3;
        firstdawn::Unit cargo=own;cargo.id=3;cargo.transport=4;cargo.activity=firstdawn::Activity::Sentry;
        firstdawn::Unit ship=own;ship.id=4;
        std::vector<firstdawn::Unit> units{enemy,own,cargo,ship};
        check(firstdawn::nextPlayerUnit(units,0,false)==own.id,"Initial selection chose a foreign unit");
        check(firstdawn::nextPlayerUnit(units,own.id,true)==ship.id,"Cycling selected embarked cargo");
        check(firstdawn::nextPlayerUnit(units,ship.id,true)==own.id,"Cycling across the list selected a foreign unit");
        check(firstdawn::nextPlayerUnit(units,enemy.id,false)==own.id,"Foreign selection was retained");
        check(firstdawn::nextPlayerUnit({enemy},own.id,false)==0,"Last friendly defeat selected the surviving enemy");
        check(firstdawn::nextPlayerUnit({},own.id,false)==0,"Empty army retained a selection");
        own.moves=0;own.activity=firstdawn::Activity::Sentry;
        check(firstdawn::nextPlayerUnit({enemy,own,cargo},0,false)==own.id,"Idle army fell back to an enemy or embarked unit");
        check(firstdawn::nextPlayerUnit({enemy,cargo},0,false)==0,"Embarked-only army exposed a selectable unit");
        check(!firstdawn::playerCanSelect(enemy),"Foreign unit can be activated");
        check(!firstdawn::playerCanSelect(cargo),"Embarked cargo can be activated");
        cargo.activity=firstdawn::Activity::Active;
        check(firstdawn::nextPlayerUnit({enemy,own,cargo},0,false)==cargo.id,"Unloaded passenger cannot be selected to go ashore");
        check(firstdawn::playerCanSelect(own),"Sleeping friendly unit cannot be activated");
        firstdawn::Tile tile;
        check(!firstdawn::unitVisibleOnMap(enemy,tile.visible,false),"Unknown enemy is visible");
        tile.explored=true;
        check(!firstdawn::unitVisibleOnMap(enemy,tile.visible,false),"Remembered terrain reveals current enemy positions");
        tile.visible=true;
        check(firstdawn::unitVisibleOnMap(enemy,tile.visible,false),"Visible enemy is hidden");
        check(firstdawn::unitVisibleOnMap(enemy,false,true),"Reveal mode hides an enemy");
        check(!firstdawn::unitVisibleOnMap(cargo,tile.visible,true),"Reveal mode draws embarked cargo over its transport");
        check(firstdawn::unitVisibleOnMap(own,false,false),"Friendly unit is hidden");
        firstdawn::City foreignCity;foreignCity.owner=1;
        tile={};
        check(!firstdawn::cityKnownOnMap(foreignCity,&tile,false),"Undiscovered foreign city name is visible");
        tile.explored=true;
        check(firstdawn::cityKnownOnMap(foreignCity,&tile,false),"Remembered foreign city disappeared");
        check(firstdawn::cityKnownOnMap(foreignCity,nullptr,true),"Reveal mode hides a foreign city");
        auto click=[&](int x,int y,firstdawn::MapArea expected) {
            int physicalX,physicalY;
            SDL_RenderLogicalToWindow(renderer,float(x),float(y),&physicalX,&physicalY);
            SDL_Event sent{}; sent.type=SDL_MOUSEBUTTONDOWN;sent.button.windowID=SDL_GetWindowID(window);
            sent.button.button=SDL_BUTTON_LEFT;sent.button.x=physicalX;sent.button.y=physicalY;
            if (SDL_PushEvent(&sent)!=1) throw std::runtime_error(SDL_GetError());
            SDL_Event received{};bool found=false;
            while (SDL_PollEvent(&received)) if (received.type==SDL_MOUSEBUTTONDOWN) {
                found=true;++checks;
                if (view.area(received.button.x,received.button.y)!=expected) throw std::runtime_error("Mouse event was scaled twice or crossed a UI boundary");
                if (expected==firstdawn::MapArea::Minimap) {
                    const auto target=view.minimapPoint(received.button.x,received.button.y);
                    if (target!=std::make_pair(40,25)) throw std::runtime_error("Minimap target changed with window size");
                }
            }
            if (!found) throw std::runtime_error("Missing mouse event");
        };
        for (const auto size : {std::make_pair(320,200),std::make_pair(960,600),std::make_pair(1280,720)}) {
            SDL_SetWindowSize(window,size.first,size.second);SDL_PumpEvents();
            SDL_Event event{};while (SDL_PollEvent(&event)) {}
            click(40,41,firstdawn::MapArea::Minimap);
            click(40,100,firstdawn::MapArea::Interface);
            click(100,25,firstdawn::MapArea::World);
            click(100,190,firstdawn::MapArea::Interface);
        }
        for (const auto canvas:{std::make_pair(640,360),std::make_pair(800,450),std::make_pair(1001,701)}) {
            SDL_SetWindowSize(window,canvas.first*2,canvas.second*2);SDL_PumpEvents();
            if (!gfx.init(renderer,canvas.first,canvas.second)) throw std::runtime_error(SDL_GetError());
            view.width=canvas.first;view.height=canvas.second;view.center(16,25);
            ++checks;if(view.columns()<=15 || view.rows()<=10) throw std::runtime_error("Larger canvas did not reveal more map tiles");
            float scaleX,scaleY;SDL_RenderGetScale(renderer,&scaleX,&scaleY);
            ++checks;if(scaleX!=2 || scaleY!=2) throw std::runtime_error("Modern viewport changed the requested 2x scale");
            SDL_Event event{};while(SDL_PollEvent(&event)) {}
            click(40,41,firstdawn::MapArea::Minimap);
            click(40,100,firstdawn::MapArea::Interface);
            click(100,25,firstdawn::MapArea::World);
            click(100,canvas.second-10,firstdawn::MapArea::Interface);
            const firstdawn::CityScreen city(canvas.first,canvas.second);
            const float cityX=city.exit.x+4.5f,cityY=city.exit.y+3.5f;
            int physicalX=0,physicalY=0;SDL_RenderLogicalToWindow(renderer,cityX,cityY,&physicalX,&physicalY);
            SDL_Event sent{};sent.type=SDL_MOUSEBUTTONDOWN;sent.button.windowID=SDL_GetWindowID(window);
            sent.button.button=SDL_BUTTON_LEFT;sent.button.x=physicalX;sent.button.y=physicalY;
            check(SDL_PushEvent(&sent)==1,"Cannot queue resized city click");
            bool found=false;
            while (SDL_PollEvent(&event)) if (event.type==SDL_MOUSEBUTTONDOWN) {
                found=true;
                check(firstdawn::CityScreen::contains(city.exit,event.button.x,event.button.y),"City click missed after window resize");
            }
            check(found,"Missing resized city click");
            float logicalX=0,logicalY=0;SDL_RenderWindowToLogical(renderer,physicalX,physicalY,&logicalX,&logicalY);
            check(firstdawn::CityScreen::contains(city.exit,int(logicalX),int(logicalY)),"City wheel position was scaled twice");
        }
        for (int scale=1;scale<=8;++scale) {
            const int w=320*scale+scale-1,h=200*scale+scale/2;
            SDL_SetWindowSize(window,w,h);SDL_PumpEvents();
            if (!gfx.init(renderer,w/scale,h/scale)) throw std::runtime_error(SDL_GetError());
            float sx,sy;SDL_RenderGetScale(renderer,&sx,&sy);
            check(sx==scale && sy==scale,"Odd window changed the integer art scale");
            firstdawn::CityScreen city(w/scale,h/scale);
            for (const auto& region:{city.map,city.change,city.exit,city.tab(2)}) {
                int x,y;float lx,ly;
                SDL_RenderLogicalToWindow(renderer,float(region.x+1),float(region.y+1),&x,&y);
                SDL_RenderWindowToLogical(renderer,x,y,&lx,&ly);
                check(firstdawn::CityScreen::contains(region,int(lx),int(ly)),"Scaled city region missed");
            }
        }
        gfx.shutdown();SDL_DestroyRenderer(renderer);renderer=nullptr;SDL_DestroyWindow(window);window=nullptr;SDL_Quit();
        std::cout<<"SDL input: "<<checks<<" checks passed\n";return 0;
    } catch (const std::exception& error) {
        if (renderer) SDL_DestroyRenderer(renderer);
        if (window) SDL_DestroyWindow(window);
        SDL_Quit();
        std::cerr<<error.what()<<'\n';return 1;
    }
}
