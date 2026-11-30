#include "Engine/Core/ApplicationEntry.h"
#include "Fermat/FermatApplication.h"
#include "RPG/GameRPG.h"
#include "KitGame/GameApp.h"

// ToyLibの起動Applicationとして登録
//TOYLIB_REGISTER_APP(GameRPG)
//TOYLIB_REGISTER_APP(GameApp)
TOYLIB_REGISTER_APP(fermat::FermatApplication)
