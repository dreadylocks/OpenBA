// Dialog/ExtensionsStringTable.rsc -- the Extensions dialog's and menu button's texts (NOT RETAIL).
// Our own table, so the game's Dialog/StringTable.rsc is never edited (the kit's README, section 5:
// "Take care with resources that might be shared"). Compiled by tools/ext_resources.sh.
// The rows' names and descriptions come from the registry (src/ext/registry.cpp) through the
// general table's "Parameter" string (@0); everything fixed is here.

StringTable resource
{
	Entry _strings
	[
		// the menu button (main menu and pause menu)
		{ String _name = "Extensions";				String _text = "Extensions"; }
		{ String _name = "ExtensionsTip";			String _text = "Turn fixes for the game's known bugs and new features on or off."; }

		// the dialog's chrome
		{ String _name = "ExtensionsTitle";			String _text = "Fixes and Extensions"; }
		{ String _name = "ExtensionsProfile";		String _text = "(profile: @0)"; }
		{ String _name = "ExtensionsTab";			String _text = "Fixes and extensions"; }
		{ String _name = "ExtensionsHeaderName";	String _text = "Name"; }
		{ String _name = "ExtensionsHeaderDesc";	String _text = "Description"; }
		{ String _name = "ExtensionsHeaderOn";		String _text = "On/Off"; }
		{ String _name = "ExtensionsToggleTip";		String _text = "Turn this fix or extension on or off. Press OK to apply."; }

		// a row's kind: the tier and the class letter (docs/extensions/DESIGN.md section 2)
		{ String _name = "ExtensionsKindFix";		String _text = "Bug fix"; }
		{ String _name = "ExtensionsKindA";			String _text = "Class A: takes effect immediately"; }
		{ String _name = "ExtensionsKindB";			String _text = "Class B: changes play, set per game"; }
		{ String _name = "ExtensionsKindC";			String _text = "Class C: extends the save, set per game"; }
		{ String _name = "ExtensionsKindOther";		String _text = "Extension"; }

		// a row's lock state
		{ String _name = "ExtensionsStateEnabled";			String _text = "Enabled"; }
		{ String _name = "ExtensionsStateDisabled";			String _text = "Disabled"; }
		{ String _name = "ExtensionsStateLockedEnabled";	String _text = "Enabled, locked for this game"; }
		{ String _name = "ExtensionsStateLockedDisabled";	String _text = "Disabled, locked for this game"; }
		{ String _name = "ExtensionsStateLockedOn";			String _text = "Disabled for this game, enabled from the next"; }
		{ String _name = "ExtensionsStateLockedOff";		String _text = "Enabled for this game, disabled from the next"; }

		// the in-game extension window (ExtensionsWindow.rsc) and ext.restricted_foods's page in it (RestrictedFoodsPage.rsc)
		{ String _name = "ExtensionsWindowTitle";	String _text = "Game extensions"; }
		{ String _name = "ExtensionsWindowTip";		String _text = "Game extensions: the pages of the extensions active in this town."; }
		{ String _name = "CopyMoveTip";		String _text = "Copy and move (Ctrl+C, Ctrl+X): click or drag a box to select buildings, roads and fields. Ctrl+C copies, Ctrl+X moves, Ctrl+V pastes again. R and T turn, click places, right-click goes back."; }
		{ String _name = "RestrictedFoodsTab";			String _text = "Foods"; }
		{ String _name = "RestrictedFoodsHint";			String _text = "Check a food to stop citizens eating it. It can still be stored, sold and cooked."; }
		{ String _name = "RestrictedFoodsParam";			String _text = "@0"; }
		{ String _name = "RestrictedFoodsCheckTip";		String _text = "Check to stop citizens eating this food."; }
		{ String _name = "RestrictedFoodsShowAll";		String _text = "Show all foods"; }
		{ String _name = "RestrictedFoodsShowAllTip";	String _text = "Unchecked: only foods your town has made or stored."; }

		// the load notices (Extensions.rsc:extension*, shown by SaveLoadDialog::DoLoad in place of
		// retail's ModMissing): @0 name, @1 the save's `ext:<id>`, @2 the saved format version
		{ String _name = "ExtensionNotInBuild";		String _text = "The following extension is not part of this version of the game.~n~n@0 [@1]~nSaved with extension version @2~n~nA save keeps the extensions it was made with, so this one cannot be played here: loading it will stop the game with an error. Do you still want to load the save game?"; }
		{ String _name = "ExtensionNewer";			String _text = "The following extension was saved by a newer version of it than this game has.~n~n@0 [@1]~nSaved with extension version @2~n~nThis version of the game cannot read it: loading this save will stop the game with an error. Do you still want to load the save game?"; }
		// the Neighbor window (ExtensionsNeighbour.rsc, ext.neighbour); its texts show @0
		{ String _name = "NeighbourParam";			String _text = "@0"; }
		{ String _name = "NeighbourTitle";			String _text = "Neighbor towns"; }
		{ String _name = "NeighbourSend";			String _text = "Send"; }
		{ String _name = "NeighbourSendGoods";		String _text = "Send"; }
		{ String _name = "NeighbourSendLivestock";	String _text = "Send animals"; }
		{ String _name = "NeighbourTabGoods";		String _text = "Goods"; }
		{ String _name = "NeighbourTabLivestock";	String _text = "Livestock"; }
		{ String _name = "NeighbourTabPeople";		String _text = "People"; }
		{ String _name = "NeighbourTabChat";		String _text = "Chat"; }
		{ String _name = "NeighbourHeadItem";		String _text = "Item"; }
		{ String _name = "NeighbourHeadStock";		String _text = "In storage"; }
		{ String _name = "NeighbourHeadSend";		String _text = "To send"; }
		{ String _name = "NeighbourHeadName";		String _text = "Name"; }
		{ String _name = "NeighbourHeadAge";		String _text = "Age"; }
		{ String _name = "NeighbourHeadWork";		String _text = "Work"; }
		{ String _name = "NeighbourHeadFamily";		String _text = "Family"; }
		{ String _name = "NeighbourStockTip";		String _text = "How many your storage holds, less what is set aside for work."; }
		{ String _name = "NeighbourCountTip";		String _text = "How many to send to your neighbor."; }
		{ String _name = "NeighbourPickTip";		String _text = "Pick to send this person to your neighbor's town."; }
		{ String _name = "NeighbourHeadAnimal";		String _text = "Animal"; }
		{ String _name = "NeighbourHeadHerd";		String _text = "You keep"; }
		{ String _name = "NeighbourHerdTip";		String _text = "How many your pastures hold, with those roaming free."; }
		{ String _name = "NeighbourHerdCountTip";	String _text = "How many to send to your neighbor. They leave your town at once."; }
		{ String _name = "NeighbourSeedTip";		String _text = "Pick to give your neighbor this seed. You keep it too."; }

		// the Multiplayer lobby (ExtensionsLobby.rsc, ext.neighbour M2)
		{ String _name = "LobbyButton";			String _text = "Multiplayer"; }
		{ String _name = "LobbyTip";			String _text = "Play next to a friend's town: create a room or join one."; }
		// the Restart to update button (ExtensionsLobby.rsc, ext.auto_update)
		{ String _name = "UpdateButton";		String _text = "Restart to update"; }
		{ String _name = "UpdateTip";			String _text = "A new OpenBA has downloaded. Restart now to install it: a game in progress is saved first and loaded again."; }
		{ String _name = "LobbyTitle";			String _text = "Neighbor towns"; }
		{ String _name = "LobbyRoom";			String _text = "Room name"; }
		{ String _name = "LobbyPassword";		String _text = "Room password"; }
		{ String _name = "LobbyTown";			String _text = "Your town"; }
		{ String _name = "LobbyRelay";			String _text = "Relay"; }
		{ String _name = "LobbyConnect";		String _text = "Connect"; }
		{ String _name = "LobbyChangeRelay";	String _text = "Change relay"; }
		{ String _name = "LobbyOpenRooms";		String _text = "Rooms"; }
		{ String _name = "LobbySearch";			String _text = "Search"; }
		{ String _name = "LobbyRefresh";		String _text = "Refresh"; }
		{ String _name = "LobbyNewRoom";		String _text = "New room"; }
		{ String _name = "LobbyBack";			String _text = "Back"; }
		{ String _name = "LobbyLoad";			String _text = "Load saved game"; }
		{ String _name = "LobbyMap";			String _text = "Map"; }
		{ String _name = "LobbyMapOneLand";		String _text = "One land"; }
		{ String _name = "LobbyMapContinents";	String _text = "Continents"; }
		{ String _name = "LobbyFooter";			String _text = "Or start your own room: you pick its map next."; }

		// ext.load_progress's line on the boot loading screen (src/ext/load_progress/): @0 / @1 the mod numbers
		{ String _name = "LoadProgressGameData";	String _text = "Loading game data"; }
		{ String _name = "LoadProgressMod";			String _text = "Loading mod @0 of @1"; }

		{ String _name = "ExtensionTurnedOff";		String _text = "The following extension is turned off, but this save was made with it.~n~n@0 [@1]~nSaved with extension version @2~n~nA save keeps the extensions it was made with, so it will be turned on for this game. Do you still want to load the save game?"; }
	]
}
