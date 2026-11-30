// Dialog/ExtensionsNeighbour.rsc -- the Neighbor window (NOT RETAIL; this fork, ext.neighbour,
// docs/fork/NEIGHBOUR_TOWNS.md sections 17 and 18). N opens and closes it in game; so does its close button.
//
// A building's window in look and manner, built from the game's own pieces by reference: the
// title bar of every building window (StandardDialog.rsc:titleBar: the title, the close button,
// the drag handle; an icon added before the title), the tab control and tab buttons of the building windows (StandardDialog.rsc:
// pageTab, Storage.rsc:buttonTabStorage / labelTabStorage), the Trading Post's item label, stock
// count and spinner (Trade.rsc), a house's resident cells (Residence.rsc). Our texts are in
// ExtensionsStringTable.rsc. Under the title: one status line (who the neighbor is, whether they
// are here), then four tabs:
//   Goods   the town's stock, one row a material (icon and name, in storage, a spinner for how
//           many to send); under it the town's seeds the neighbor lacks, a check box each (the
//           farm windows' icon and name); and Send: every material set above 0 goes in one parcel,
//           the picked seeds in another;
//   Livestock  the town's animals by kind (the same row: icon and name, how many, a spinner) and
//           Send animals: every kind set above 0 goes in one parcel;
//   People  the town's citizens, one row each (a check box, name, gender, age, work, family) and
//           the send button; a line under the list says what the move does to the families;
//   Chat    the newest lines of the exchange (chat both ways, what was sent and what arrived) and
//           a line to type in.
//
// Controller: src/ext/neighbour/neighbour_panel.cpp. It looks up, by name: labelTitle,
// buttonClose, borderTitle (the title bar's), textStatus, listGoods, headSeeds, listSeeds,
// textGoodsNote, buttonSendGoods, labelTabLivestock, listLivestock, textLivestockWhy,
// textLivestockNote, buttonSendLivestock, listPeople, textPeopleNote, textPeopleWhy,
// buttonSendPeople, captionSendPeople, listLog, editChat, buttonSend; and in each row made from the
// templates below: labelGoods, numberGoodsStock, spinnerGoods; checkPerson, textPersonName,
// imageFemale, imageMale (the gender group's), textPersonAge, textPersonWork, textPersonFamily (a
// chat row is one text); labelLivestock, numberLivestockCount, spinnerLivestock; checkSeed, labelSeed.
// Every text of ours shows the table's "NeighbourParam" (@0), which the controller fills.
//
// The lobby (ExtensionsLobby.rsc) derives from note, value, button and caption: keep them.

// No flags: not Modal, not PauseGame, not FirstDraw, like the game's building and utility windows
// (FirstDraw would hide the toolbar, Modal would take the world's clicks). The town goes on, the
// world and the other windows take clicks, and Esc does what it does over a building window (the
// game's menu) -- except while the chat line has the keys, when it only ends the typing.
Dialog resource
{
	ElementDescription _rootElement = "dialogRoot";
	ElementDescription _templates [ "rowGoods" "rowPerson" "rowLog" "rowLivestock" "rowSeed" ]	// GetTemplate(0..4): one row each
}

// TopLeft, as StandardDialog's own root: the controller places the window with SetUpperLeft.
GroupDescription dialogRoot
{
	Alignment _alignment = TopLeft; ElementDescription _elements [ "SharedElements.rsc:dialogBorder" "dialogBody" ]
}

RibbonDescription dialogBody
{
	bool _vertical = true; int _cellPad = 4;
	int _leftPad = 8; int _rightPad = 8; int _topPad = 8; int _bottomPad = 8;
	ElementDescription _elements [ "titleBar" "textStatus" "tabNeighbour" ]
}

// The building windows' title bar (its drag handle, its title, its close button), with an icon
// before the title: the game's handshake (the Trading Post's Trade tab).
GroupDescription titleBar : "StandardDialog.rsc:titleBar"
{
	ElementDescription _elements [ "StandardDialog.rsc:borderTitle" "titleGroup" "StandardDialog.rsc:userTitle" ]
}
RibbonDescription titleGroup : "StandardDialog.rsc:labelTitleGroup"
{
	int _cellPad = 6; ElementDescription _elements [ "imageTitle" "StandardDialog.rsc:labelTitle" ]
}
ImageDescription imageTitle
{
	SpriteSheet _spriteSheet = "SpriteSheet.rsc"; String _spriteName = "TradeTab"; Alignment _alignment = MidLeft;
}

// The texts: the Mods list's name text (normal) and a small note, both showing @0.
TextDescription value : "Mod.rsc:textModName"
{
	StringTable _stringTable = "ExtensionsStringTable.rsc"; String _text = "NeighbourParam";
	Alignment _alignment = MidLeft;
}
TextDescription note
{
	Font _font = "Font/FontSmall.rsc";
	StringTable _stringTable = "ExtensionsStringTable.rsc"; String _text = "NeighbourParam";
	Alignment _alignment = MidLeft;
}

TextDescription textStatus : "note" { int _minWidth = 476; int _leftPad = 2; }

// A button with our caption: the shared Ok button's frame, a text in it.
ButtonDescription button : "SharedElements.rsc:buttonOk"
{
	ElementDescription _content = "caption";
}
TextDescription caption : "Mod.rsc:labelMod"
{
	StringTable _stringTable = "ExtensionsStringTable.rsc"; String _text = "NeighbourParam";
	Alignment _alignment = MidCenter;
}
TextDescription captionSend       : "caption" { String _text = "NeighbourSend"; }
TextDescription captionGoods      : "caption" { String _text = "NeighbourSendGoods"; }
TextDescription captionLivestock  : "caption" { String _text = "NeighbourSendLivestock"; }
TextDescription captionSendPeople : "caption" { }		// "Send 2 people": the controller's

ButtonDescription buttonSend       : "button" { ElementDescription _content = "captionSend"; int _minWidth = 76; }
ButtonDescription buttonSendGoods  : "button" { ElementDescription _content = "captionGoods"; int _minWidth = 110; }
ButtonDescription buttonSendLivestock : "button" { ElementDescription _content = "captionLivestock"; int _minWidth = 110; }
ButtonDescription buttonSendPeople : "button" { ElementDescription _content = "captionSendPeople"; int _minWidth = 110; }

// ---- The tabs: a building window's tab control and tab buttons ---------------------------------

TabDescription tabNeighbour : "StandardDialog.rsc:pageTab"
{
	Tab _tabs
	[
		{ ElementDescription _button = "buttonTabGoods";	ElementDescription _content = "pageGoods"; }
		{ ElementDescription _button = "buttonTabLivestock";	ElementDescription _content = "pageLivestock"; }
		{ ElementDescription _button = "buttonTabPeople";	ElementDescription _content = "pagePeople"; }
		{ ElementDescription _button = "buttonTabChat";		ElementDescription _content = "pageChat"; }
	]
}

// The stockpile's Inventory tab button, with our label (its icon from the game's sprite sheet).
ButtonDescription buttonTabGoods  : "Storage.rsc:buttonTabStorage" { ElementDescription _content = "labelTabGoods"; }
ButtonDescription buttonTabLivestock : "Storage.rsc:buttonTabStorage" { ElementDescription _content = "labelTabLivestock"; }
ButtonDescription buttonTabPeople : "Storage.rsc:buttonTabStorage" { ElementDescription _content = "labelTabPeople"; }
ButtonDescription buttonTabChat   : "Storage.rsc:buttonTabStorage" { ElementDescription _content = "labelTabChat"; }
LabelDescription labelTabGoods : "Storage.rsc:labelTabStorage"
{
	StringTable _stringTable = "ExtensionsStringTable.rsc"; String _text = "NeighbourTabGoods";
}
// The game has no livestock tab icon: the controller puts the icon of an animal the town keeps here.
LabelDescription labelTabLivestock : "Storage.rsc:labelTabStorage"
{
	StringTable _stringTable = "ExtensionsStringTable.rsc"; String _text = "NeighbourTabLivestock";
}
LabelDescription labelTabPeople : "Storage.rsc:labelTabStorage"
{
	StringTable _stringTable = "ExtensionsStringTable.rsc"; String _text = "NeighbourTabPeople";
	SpriteSheet _spriteSheet = "SpriteSheet.rsc"; String _spriteName = "ResidenceTab";
}
LabelDescription labelTabChat : "Storage.rsc:labelTabStorage"
{
	StringTable _stringTable = "ExtensionsStringTable.rsc"; String _text = "NeighbourTabChat";
	SpriteSheet _spriteSheet = "ExtensionsSprites.rsc"; String _spriteName = "NeighbourChat";	// ours: the game has no speech icon
}

// A column heading: the Trading Post's (a highlighted cell, small font), our text. Over a house's
// resident cells (the People tab) the heading is one of those cells, highlighted, so the columns line up.
TextDescription head : "Trade.rsc:headerStoreItem"
{
	StringTable _stringTable = "ExtensionsStringTable.rsc"; String _text = "NeighbourParam";
}
TextDescription headCell : "Residence.rsc:textName"
{
	ElementDescription _border = "SharedElements.rsc:flatButtonHighlightBorder";
	StringTable _stringTable = "ExtensionsStringTable.rsc"; String _text = "NeighbourParam";
}
// An empty heading over a column of icons.
TextDescription headBlank : "note" { }

// The scrolling list every tab shows: the Mods dialog's list box around a vertical list of rows.
ContainerDescription box : "Mod.rsc:tableList"
{
	int _requestedWidth = 480; int _requestedHeight = 190; ElementDescription _content = "list";
}
RibbonDescription list : "Mod.rsc:tableMods" { }

// A tab's last line: a note and its button.
TextDescription footNote : "note" { int _minWidth = 364; }

// ---- Goods -------------------------------------------------------------------------------------

// The materials, then the seeds (the two boxes together as tall as the People tab's one).
RibbonDescription pageGoods
{
	bool _vertical = true; int _cellPad = 4; int _topPad = 6;
	ElementDescription _elements [ "headGoods" "boxGoods" "headSeeds" "boxSeeds" "footGoods" ]
}
RibbonDescription headGoods
{
	int _cellPad = 2; int _leftPad = 2;
	ElementDescription _elements [ "headGoodsItem" "headGoodsStock" "headGoodsSend" ]
}
TextDescription headGoodsItem  : "head" { String _text = "NeighbourHeadItem";  int _minWidth = 340; }
TextDescription headGoodsStock : "head" { String _text = "NeighbourHeadStock"; int _minWidth = 70; }
TextDescription headGoodsSend  : "head" { String _text = "NeighbourHeadSend";  int _minWidth = 46; }

ContainerDescription boxGoods : "box" { int _requestedHeight = 110; ElementDescription _content = "listGoods"; }
RibbonDescription listGoods : "list" { }

// One material: the Trading Post's item label (its icon and name), stored count and spinner.
RibbonDescription rowGoods
{
	int _cellPad = 2; int _leftPad = 2;
	ElementDescription _elements [ "labelGoods" "numberGoodsStock" "spinnerGoods" ]
}
LabelDescription labelGoods : "Trade.rsc:labelItem"
{
	StringTable _stringTable = "ExtensionsStringTable.rsc"; String _text = "NeighbourParam";
	int _minWidth = 340;
}
NumberDescription numberGoodsStock : "Trade.rsc:numberItemStoredLarge"
{
	int _minWidth = 70;
	StringTable _toolTipStringTable = "ExtensionsStringTable.rsc"; String _toolTipText = "NeighbourStockTip";
}
SpinnerDescription spinnerGoods : "Trade.rsc:spinnerItemCount"
{
	StringTable _toolTipStringTable = "ExtensionsStringTable.rsc"; String _toolTipText = "NeighbourCountTip";
}

// The seeds: the heading says whose list it is ("Seeds Brookvale does not have"), the controller's.
TextDescription headSeeds : "head" { int _minWidth = 476; }
ContainerDescription boxSeeds : "box" { int _requestedHeight = 62; ElementDescription _content = "listSeeds"; }
RibbonDescription listSeeds : "list" { }

// One seed: the People tab's check box, the Trading Post's item label (the farm windows' icon and name).
RibbonDescription rowSeed
{
	int _cellPad = 2; int _leftPad = 2;
	ElementDescription _elements [ "checkSeed" "labelSeed" ]
}
CheckDescription checkSeed : "checkPerson"
{
	StringTable _toolTipStringTable = "ExtensionsStringTable.rsc"; String _toolTipText = "NeighbourSeedTip";
}
LabelDescription labelSeed : "labelGoods" { int _minWidth = 300; }

RibbonDescription footGoods
{
	int _cellPad = 6;
	ElementDescription _elements [ "textGoodsNote" "buttonSendGoods" ]
}
TextDescription textGoodsNote : "footNote" { }

// ---- Livestock ---------------------------------------------------------------------------------

RibbonDescription pageLivestock
{
	bool _vertical = true; int _cellPad = 4; int _topPad = 6;
	ElementDescription _elements [ "headLivestock" "boxLivestock" "textLivestockWhy" "footLivestock" ]
}
RibbonDescription headLivestock
{
	int _cellPad = 2; int _leftPad = 2;
	ElementDescription _elements [ "headLivestockKind" "headLivestockCount" "headLivestockSend" ]
}
TextDescription headLivestockKind  : "head" { String _text = "NeighbourHeadAnimal"; int _minWidth = 340; }
TextDescription headLivestockCount : "head" { String _text = "NeighbourHeadHerd";   int _minWidth = 70; }
TextDescription headLivestockSend  : "head" { String _text = "NeighbourHeadSend";   int _minWidth = 46; }

ContainerDescription boxLivestock : "box" { ElementDescription _content = "listLivestock"; }
RibbonDescription listLivestock : "list" { }

// One kind of animal: a goods row's pieces (the icon and name, how many, a spinner), our tool tips.
RibbonDescription rowLivestock
{
	int _cellPad = 2; int _leftPad = 2;
	ElementDescription _elements [ "labelLivestock" "numberLivestockCount" "spinnerLivestock" ]
}
LabelDescription labelLivestock : "labelGoods" { }
NumberDescription numberLivestockCount : "numberGoodsStock"
{
	StringTable _toolTipStringTable = "ExtensionsStringTable.rsc"; String _toolTipText = "NeighbourHerdTip";
}
SpinnerDescription spinnerLivestock : "spinnerGoods"
{
	StringTable _toolTipStringTable = "ExtensionsStringTable.rsc"; String _toolTipText = "NeighbourHerdCountTip";
}

// Where the animals go, then the note and the button.
TextDescription textLivestockWhy : "note" { int _minWidth = 476; int _leftPad = 2; }
RibbonDescription footLivestock
{
	int _cellPad = 6;
	ElementDescription _elements [ "textLivestockNote" "buttonSendLivestock" ]
}
TextDescription textLivestockNote : "footNote" { }

// ---- People ------------------------------------------------------------------------------------

RibbonDescription pagePeople
{
	bool _vertical = true; int _cellPad = 4; int _topPad = 6;
	ElementDescription _elements [ "headPeople" "boxPeople" "textPeopleWhy" "footPeople" ]
}
RibbonDescription headPeople
{
	int _cellPad = 2; int _leftPad = 2;
	ElementDescription _elements [ "headPersonPick" "headPersonName" "headPersonGender" "headPersonAge" "headPersonWork" "headPersonFamily" ]
}
// The widths are the row's below: the check box and the gender icon are 19 and 20 wide.
TextDescription headPersonPick   : "headBlank" { int _minWidth = 19; }
TextDescription headPersonName   : "headCell" { String _text = "NeighbourHeadName";   int _minWidth = 74; }
TextDescription headPersonGender : "headBlank" { int _minWidth = 20; }
TextDescription headPersonAge    : "headCell" { String _text = "NeighbourHeadAge";    int _minWidth = 24; }
TextDescription headPersonWork   : "headCell" { String _text = "NeighbourHeadWork";   int _minWidth = 82; }
TextDescription headPersonFamily : "headCell" { String _text = "NeighbourHeadFamily"; int _minWidth = 195; }

ContainerDescription boxPeople : "box" { ElementDescription _content = "listPeople"; }
RibbonDescription listPeople : "list" { }

// One townsperson: the check box (the Extensions dialog's), then a house's resident cells: the
// name, the gender icon, the age, the work; and how they belong to their family.
RibbonDescription rowPerson
{
	int _cellPad = 2; int _leftPad = 2;
	ElementDescription _elements [ "checkPerson" "textPersonName" "Residence.rsc:groupGender" "textPersonAge" "textPersonWork" "textPersonFamily" ]
}
CheckDescription checkPerson : "Extensions.rsc:checkLoaded"
{
	StringTable _toolTipStringTable = "ExtensionsStringTable.rsc"; String _toolTipText = "NeighbourPickTip";
}
TextDescription textPersonName   : "Residence.rsc:textName" { int _minWidth = 74; }
TextDescription textPersonAge    : "Residence.rsc:textAge"  { int _minWidth = 24; }
TextDescription textPersonWork   : "Residence.rsc:textName" { int _minWidth = 82; }
TextDescription textPersonFamily : "Residence.rsc:textName" { int _minWidth = 195; }

// What the move does (who parts from whom), or why it cannot go yet.
TextDescription textPeopleWhy : "note" { int _minWidth = 476; int _leftPad = 2; }
RibbonDescription footPeople
{
	int _cellPad = 6;
	ElementDescription _elements [ "textPeopleNote" "buttonSendPeople" ]
}
TextDescription textPeopleNote : "footNote" { }

// ---- Chat --------------------------------------------------------------------------------------

RibbonDescription pageChat
{
	bool _vertical = true; int _cellPad = 4; int _topPad = 6;
	ElementDescription _elements [ "boxLog" "rowChat" ]
}
ContainerDescription boxLog : "box" { int _requestedHeight = 236; ElementDescription _content = "listLog"; }
RibbonDescription listLog : "list" { }
TextDescription rowLog : "note" { int _minWidth = 460; int _leftPad = 4; }

// The New Game dialog's name box, longer, and Send.
RibbonDescription rowChat
{
	int _cellPad = 6; ElementDescription _elements [ "editChat" "buttonSend" ]
}
EditDescription editChat : "NewGame.rsc:editName"
{
	// As wide as a full line (an edit box widens with its text): 80 characters fit in 398 at this font.
	int _maxLength = 80; int _minWidth = 398; String _text = "";
	String _filter = "";		// any character (the name box allows letters only)
}
