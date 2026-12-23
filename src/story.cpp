// =====================================================================
//  THE STORY - edit this file to change the lore. No other file needs
//  to change.
//
//  * Text wraps and splits into pages by itself.
//  * \n starts a new page.
//  * {name} becomes the hedgehog's name.
//  * Letters, digits and . , ! - + : / ' ? are available.
// =====================================================================
#include "story.h"

const char* const kDefaultName = "Hazel";

const char* const kIntroSpeaker = "Granny Thistle";
const char* const kIntro =
    "The Lantern Oak has always glowed over Mossy Hollow, so that small things may sleep safely.\n"
    "Last night its light went out. Four embers, one for each season, blew away on the wind.\n"
    "And something came out of the dark. We call it the Gloom.\n"
    "You are little, {name}, but nobody carries things like a hedgehog. Bring our embers home!";

// Each finished chapter returns one ember to the Lantern Oak.
const Chapter kChapterList[kChapters] = {
    {"The Golden Wood", 0},
    {"The Long Night", 1},
    {"Waking Meadow", 2},
    {"The High Sun", 3},
};

const Mission kMissionList[kMissions] = {
    // ---- Chapter 1: autumn ------------------------------------------
    {"First Supper", Goal::Gather, 25, 0, 78, STUMP | ROCK, 0, "Granny Thistle",
     "Nobody saves a forest on an empty tummy. Fill your spines, dear!",
     "That will do nicely. Now go and see Pim the mole. He has been digging again."},
    {"Leaf It to Me", Goal::Piles, 6, 0, 80, STUMP | ROCK | THISTLE, 0, "Pim the Mole",
     "I saw the ember fall in a leaf pile! Er, one of them. Roll right through and look!",
     "Not here? Then the owls have it. Oh dear. Oh dear, oh dear."},
    {"Old Owl Road", Goal::Reach, 450, 0, 86, STUMP | IVY | THISTLE | OWL, 0, "Old Hoot",
     "Whooo walks my road? If you can keep your head down, {name}, we may talk.",
     "I was not hunting you, small one. I was guarding this.\nYou found the Autumn Ember!"},
    // ---- Chapter 2: winter ------------------------------------------
    {"Lantern Walk", Goal::Reach, 400, 0, 78, STUMP | ROCK | IVY, DARK, "Old Hoot",
     "The nights are longer without the Oak. Take my lantern and stay in its light.",
     "Did you hear it breathing? It was following you, {name}."},
    {"Frostberry Post", Goal::Deliver, 400, 4, 88, ROCK | THISTLE | IVY | LEAVES, 0, "Mrs Dormouse",
     "My babies woke up early and they are hungry! Please bring us some berries.",
     "Bless your prickles! The ember went over the frozen hill. Something was chasing it."},
    {"The Gloom Wakes", Goal::Reach, 500, 0, 98, STUMP | ROCK | THISTLE | IVY, CHASE, "???",
     "... little light ... come back ...",
     "... wait ...\nYou found the Winter Ember! But why did the Gloom sound so sad?"},
    // ---- Chapter 3: spring ------------------------------------------
    {"Spring in Step", Goal::Bounce, 6, 0, 84, ROCK | PUDDLE | STUMP, 0, "Tansy the Hare",
     "Slowpoke! You will never catch an ember with your feet on the ground. Bounce!",
     "Ha! Not bad for a pincushion."},
    {"Berry Social", Goal::Gather, 60, 0, 96, STUMP | PUDDLE | OWL | THISTLE, 0, "Granny Thistle",
     "The whole Hollow is awake and there is a party! We need strawberries. Many of them.",
     "Save one for the Gloom, you say? What a kind, odd idea, {name}."},
    {"Puddle Parade", Goal::Reach, 600, 0, 110, PUDDLE | TOADSTOOL | IVY | ROCK, 0, "Tansy the Hare",
     "The ember is floating down the brook! Last one there is a soggy sock!",
     "Fine, you win. You found the Spring Ember!"},
    // ---- Chapter 4: summer ------------------------------------------
    {"Golden Orchard", Goal::Golden, 4, 0, 96, STUMP | THISTLE | LEAVES, 0, "Pim the Mole",
     "Golden apples glow in the dark, you know. Bounce up and get some. I have a plan!",
     "Step one, apples. Step two, er, you go and be brave."},
    {"Race the Sunset", Goal::Reach, 800, 0, 132, EVERYTHING, 0, "Old Hoot",
     "The last ember burns at the edge of the day. Run, {name}! Run as you never have!",
     "You found the Summer Ember! One road left, and it is the dark one."},
    {"Into the Gloom", Goal::Reach, 650, 0, 104, STUMP | ROCK | IVY | OWL, DARK | CHASE, "The Gloom",
     "... so cold when the light went out ... do not leave me ...",
     "... you stopped. You are not afraid?\n"
     "It was never a monster. It was only lonely, and scared of the dark.\n"
     "Now carry the embers to the Lantern Oak, {name}. And leave room for one more."},
};

// The last stop on the map opens after every mission and plays the ending.
const char* const kOakName = "Lantern Oak";

// One caption per moment of the ending. Up to about 21 letters: they do not wrap,
// and longer ones shrink.
const char* const kEnding[kEndingLines] = {
    "Home at last, {name}!",   // walking up to the tree
    "One for each season.",    // the embers fly into the branches
    "The Lantern Oak woke!",   // the tree lights up
    "Something followed...",   // the Gloom comes closer
    "Room for one more.",      // sharing an apple
    "Nobody sleeps alone.",    // asleep under the tree
};
