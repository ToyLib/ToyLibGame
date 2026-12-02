#include "Engine/Core/ApplicationEntry.h"
#include "Fermat/FermatApplication.h"
#include "RPG/GameRPG.h"
#include "OniTaiji/GameApp.h"

// ToyLibの起動Applicationとして登録
//TOYLIB_REGISTER_APP(GameRPG)
//TOYLIB_REGISTER_APP(onitaiji::GameApp)
TOYLIB_REGISTER_APP(fermat::FermatApplication)
