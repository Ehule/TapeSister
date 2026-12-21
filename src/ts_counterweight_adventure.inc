/* Original Tape Temple chambers. Each lowercase contact latches the
   corresponding uppercase bridge. A raised bridge is ordinary floor for
   both the player and cargo. Asterisks are destinations, dots are floor. */
static const struct {
    const char *name;
    const char *rows[8];
    unsigned char voices[4];
} chambers[]={
    {"THREAD THE REEL",{
        "        ",
        "        ",
        " ...  ..",
        " @$.aA.*",
        " .... ..",
        "        ",
        "        ",
        "        "},{CW_COPPER}},
    {"GLASS WELL",{
        "  ...   ",
        "  .*..  ",
        "  ...   ",
        "   A    ",
        " ..a... ",
        " .$.... ",
        " @..... ",
        "  ...   "},{CW_GLASS}},
    {"TWIN SPOOLS",{
        "        ",
        " ... ...",
        " ... .$.",
        " .$aA..*",
        " @.. ...",
        "  .. .*.",
        "     ...",
        "        "},{CW_WIND,CW_BRASS}},
    {"RETURN PATH",{
        "   ...  ",
        "   .*.  ",
        "   ...  ",
        "    A   ",
        " ..a... ",
        " ..$.$. ",
        " .@.... ",
        "  .*.   "},{CW_WATER,CW_COPPER}},
    {"CROSSFEED",{
        "     ...",
        "     .@.",
        "     .$.",
        "     .a.",
        "      A ",
        ".. ...b.",
        "*..B....",
        ".. ....."},{CW_GOLD}},
    {"THE BELFRY",{
        " ... ...",
        " .*..*..",
        " ... ...",
        "  A   B ",
        " .a...b.",
        " .$..$..",
        " ....@..",
        "   ...  "},{CW_ARGENT,CW_GLASS}},
    {"SPLIT HEAD",{
        "  ...   ",
        "  .*. ..",
        "  ... ..",
        "   B  *.",
        "...b. A ",
        "..$.a...",
        ".$..@$.*",
        " ... ..."},{CW_STEEL,CW_FIRE,CW_WIND}},
    {"INNER SANCTUM",{
        "..*.. ..",
        ".....A.*",
        " .B   ..",
        "  b...  ",
        " ...a.$.",
        " .......",
        " ..@.$$*",
        "  ..... "},{CW_STONE,CW_BRASS,CW_SPACE}}
};
_Static_assert(sizeof chambers/sizeof *chambers==CW_CHAMBERS,"Adventure count");

static int chamber_index(const TsCwBoard *b)
{
    return (b->stage-1)%CW_CHAMBERS;
}

TsCwPassage ts_cw_passage(const TsCwBoard *b)
{
    TsCwPassage p={0};
    if(b->campaign!=CW_ADVENTURE || b->warehouse<0 || b->stage<1)return p;
    int index=chamber_index(b);
    p.name=chambers[index].name;
    for(int n=0;n<64;n++){
        char c=chambers[index].rows[n/8][n%8];
        if(c=='a' || c=='b')p.key[c-'a']|=UINT64_C(1)<<n;
        if(c=='A' || c=='B')p.span[c-'A']|=UINT64_C(1)<<n;
    }
    return p;
}

static void adventure_stage(TsCwBoard *b)
{
    int index=chamber_index(b),start=0;
    uint64_t floor=0,boxes=0,goals=0;
    for(int n=0;n<64;n++){
        char c=chambers[index].rows[n/8][n%8];
        uint64_t bit=UINT64_C(1)<<n;
        if(c!=' ')floor|=bit;
        if(c=='@')start=n;
        if(c=='$')boxes|=bit;
        if(c=='*')goals|=bit;
    }
    warehouse_setup(b,floor,boxes,goals,start,0);
    for(int i=1;i<b->board.count;i++){
        TsCwPiece *piece=&b->board.piece[i];
        piece->material=chambers[index].voices[i-1];
        piece->kg=weight[piece->material];
    }
}
