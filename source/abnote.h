/* Detailed ability notes, Gen IV rules. Made by shared/tools/ability_notes.py, do not edit by hand. */
#ifndef ABNOTE_H
#define ABNOTE_H
#define ABNOTE_N 123
static const char *const abNote[ABNOTE_N + 1] = {
    "",
    "Out of battle: while it leads your party, wild Pokemon show up half as often. In battle it does nothing.",   /* 1 Stench */
    "Makes it rain as soon as it enters battle, until another weather replaces it. Rain: Water moves +50%, Fire moves -50%, Thunder cannot miss, Solar Beam is halved, and Synthesis, Moonlight and Morning Sun heal only 1/4.",   /* 2 Drizzle */
    "Raises its Speed by one stage at the end of every turn it stays in battle, up to +6. The boost is lost when it switches out.",   /* 3 Speed Boost */
    "Critical hits can never land on it. Moves used by a Pokemon with Mold Breaker ignore this.",   /* 4 Battle Armor */
    "One-hit KO moves (Fissure, Guillotine, Horn Drill, Sheer Cold) fail against it. A normal hit can still knock it out.",   /* 5 Sturdy */
    "While it is on the field, nobody can use Explosion or Selfdestruct, and Aftermath does not work. This covers both sides of the battle.",   /* 6 Damp */
    "It cannot be paralyzed by anything, such as Thunder Wave, Body Slam or the Static ability.",   /* 7 Limber */
    "In a sandstorm its evasion rises (foes hit it 20% less often) and it takes no sandstorm damage. Out of battle: halves wild encounters while a sandstorm blows.",   /* 8 Sand Veil */
    "When a foe hits it with a contact move there is a 30% chance that foe is paralyzed. Out of battle: while it leads your party, Electric-type wild Pokemon are picked 50% of the time when the area has any.",   /* 9 Static */
    "Electric moves, Thunder Wave included, do no damage to it. Instead it recovers 1/4 of its max HP.",   /* 10 Volt Absorb */
    "Water moves do no damage to it. Instead it recovers 1/4 of its max HP.",   /* 11 Water Absorb */
    "It cannot be infatuated, whether by Attract or by the Cute Charm ability.",   /* 12 Oblivious */
    "While it is on the field, weather has no effect on anyone: no rain or sun boosts, no sandstorm or hail damage, and abilities that need weather stop working. The weather itself carries on.",   /* 13 Cloud Nine */
    "Its moves are 30% more accurate (a 70% move hits 91% of the time). Out of battle: while it leads your party, wild Pokemon hold items more often (the rare item chance rises from 5% to 20%).",   /* 14 Compoundeyes */
    "It cannot fall asleep: sleep moves, Yawn and Rest all fail on it.",   /* 15 Insomnia */
    "When a damaging move hits it, it turns into that move's type until it switches out.",   /* 16 Color Change */
    "It cannot be poisoned. This covers normal poison and Toxic poison.",   /* 17 Immunity */
    "Fire moves, Will-O-Wisp included, do nothing to it. After absorbing one, its own Fire moves do 50% more damage while it stays in battle.",   /* 18 Flash Fire */
    "The added effects of moves that hit it are blocked: burn chance, stat drops, flinching and so on. The damage still goes through.",   /* 19 Shield Dust */
    "It cannot be confused, including by Swagger, Supersonic or the confusion at the end of Outrage, Thrash and Petal Dance.",   /* 20 Own Tempo */
    "Roar and Whirlwind fail on it, so it cannot be forced out of battle.",   /* 21 Suction Cups */
    "When it enters battle, every foe loses one stage of Attack. Clear Body, White Smoke and Hyper Cutter block this. Out of battle: while it leads your party, wild Pokemon 5 or more levels below it skip you 50% of the time.",   /* 22 Intimidate */
    "Foes cannot switch out or run away while it is on the field. Another Pokemon with Shadow Tag is not trapped. U-turn and Baton Pass still work.",   /* 23 Shadow Tag */
    "A Pokemon that hits it with a contact move loses 1/8 of its own max HP. Each hit of a multi-hit move triggers it.",   /* 24 Rough Skin */
    "Only super effective moves can damage it, so almost every other attack fails. Poison, burn, weather and other indirect damage still hurt. Mold Breaker ignores it.",   /* 25 Wonder Guard */
    "It floats: Ground moves miss it, and Spikes, Toxic Spikes and Arena Trap do not touch it. Gravity, Iron Ball and Ingrain bring it down to the ground.",   /* 26 Levitate */
    "When a foe hits it with a contact move there is a 30% chance that foe is put to sleep, paralyzed or poisoned (about 10% each).",   /* 27 Effect Spore */
    "When a foe gives it a burn, poison or paralysis, the foe gets the same condition. Sleep and freeze are not passed on. Out of battle: while it leads your party, wild Pokemon have its Nature 50% of the time.",   /* 28 Synchronize */
    "Other Pokemon cannot lower its stats with moves or abilities (Growl, Acid, Intimidate...). It can still lower its own, for example with Overheat.",   /* 29 Clear Body */
    "All its status problems are cured when it switches out. It does not cure anything while it stays in battle.",   /* 30 Natural Cure */
    "In double battles it draws every single-target Electric move to itself. It takes normal damage from them.",   /* 31 Lightningrod */
    "Doubles the chance of the added effects of its moves. A 30% flinch chance such as Air Slash becomes 60%.",   /* 32 Serene Grace */
    "Its Speed is doubled in rain.",   /* 33 Swift Swim */
    "Its Speed is doubled in harsh sunlight.",   /* 34 Chlorophyll */
    "Out of battle: while it leads your party, wild Pokemon show up twice as often. It does nothing in battle.",   /* 35 Illuminate */
    "When it enters battle, it copies the ability of a random foe. A few abilities cannot be copied, such as Multitype and Trace.",   /* 36 Trace */
    "Doubles its Attack stat for physical moves.",   /* 37 Huge Power */
    "When a foe hits it with a contact move there is a 30% chance that foe is poisoned.",   /* 38 Poison Point */
    "It cannot flinch.",   /* 39 Inner Focus */
    "It cannot be frozen. Out of battle: if it is in your party, Eggs need half as many steps to hatch.",   /* 40 Magma Armor */
    "It cannot be burned.",   /* 41 Water Veil */
    "Steel-type foes cannot switch out or run away while it is on the field. Out of battle: while it leads your party, Steel-type wild Pokemon are picked 50% of the time when the area has any.",   /* 42 Magnet Pull */
    "Sound-based moves do nothing to it: Hyper Voice, Sing, Screech, Roar, Growl, Bug Buzz, Perish Song and similar.",   /* 43 Soundproof */
    "It recovers 1/16 of its max HP at the end of every turn in rain.",   /* 44 Rain Dish */
    "Brings a sandstorm as soon as it enters battle, until another weather replaces it. The storm hurts everything for 1/16 max HP each turn except Rock, Ground and Steel types, and Rock types get +50% Sp. Def.",   /* 45 Sand Stream */
    "Moves aimed at it use 2 PP instead of 1. Out of battle: while it leads your party, higher-level wild Pokemon show up more often.",   /* 46 Pressure */
    "Fire and Ice moves do only half damage to it.",   /* 47 Thick Fat */
    "Sleep wears off twice as fast: the sleep counter drops by 2 each turn instead of 1.",   /* 48 Early Bird */
    "When a foe hits it with a contact move there is a 30% chance that foe is burned. Out of battle: if it is in your party, Eggs need half as many steps to hatch.",   /* 49 Flame Body */
    "You can always run from wild Pokemon, even slower ones. It does not help in trainer battles.",   /* 50 Run Away */
    "Other Pokemon cannot lower its accuracy (Sand-Attack, Flash, Mud-Slap...). Out of battle: while it leads your party, wild Pokemon 5 or more levels below it skip you 50% of the time.",   /* 51 Keen Eye */
    "Other Pokemon cannot lower its Attack, including with Intimidate.",   /* 52 Hyper Cutter */
    "After a battle, a Pokemon that holds nothing has a 10% chance of finding an item. What it finds depends on its level. It needs to be in your party and not have fainted.",   /* 53 Pickup */
    "It can only use a move every other turn. On the turns in between it loafs around.",   /* 54 Truant */
    "Its physical moves hit 50% harder but 20% less accurately. Out of battle: while it leads your party, higher-level wild Pokemon show up more often.",   /* 55 Hustle */
    "When a foe hits it with a contact move there is a 30% chance that foe becomes infatuated, but only if the two are opposite genders. An infatuated Pokemon has a 50% chance each turn of being too in love to attack. It lasts until the infatuated Pokemon switches out or the Pokemon it loves leaves the field. Out of battle: while it leads your party, wild Pokemon are the opposite gender about 2/3 of the time.",   /* 56 Cute Charm */
    "In a double battle its Sp. Atk is +50% if its partner has the Minus ability. It does nothing on its own.",   /* 57 Plus */
    "In a double battle its Sp. Atk is +50% if its partner has the Plus ability. It does nothing on its own.",   /* 58 Minus */
    "Castform only. Its type and form change with the weather: Sunny Form (Fire) in sun, Rainy Form (Water) in rain, Snowy Form (Ice) in hail, normal otherwise.",   /* 59 Forecast */
    "Its held item cannot be stolen, swapped or knocked off by foes (Thief, Covet, Trick, Knock Off...).",   /* 60 Sticky Hold */
    "At the end of every turn it has a 33% chance of curing its own status problem.",   /* 61 Shed Skin */
    "When it has a status problem, its Attack is +50%, and a burn no longer halves its Attack.",   /* 62 Guts */
    "When it has a status problem, its Defense is +50%.",   /* 63 Marvel Scale */
    "A Pokemon that drains HP from it (Giga Drain, Absorb, Leech Seed...) loses that much HP instead of gaining it.",   /* 64 Liquid Ooze */
    "When its HP is 1/3 or less, its Grass moves do 50% more damage.",   /* 65 Overgrow */
    "When its HP is 1/3 or less, its Fire moves do 50% more damage.",   /* 66 Blaze */
    "When its HP is 1/3 or less, its Water moves do 50% more damage.",   /* 67 Torrent */
    "When its HP is 1/3 or less, its Bug moves do 50% more damage.",   /* 68 Swarm */
    "It takes no recoil damage from its own moves, such as Double-Edge, Brave Bird, Take Down or Head Smash. It still takes crash damage from High Jump Kick.",   /* 69 Rock Head */
    "Brings harsh sunlight as soon as it enters battle, until another weather replaces it. Sun: Fire moves +50%, Water moves -50%, Thunder is only 50% accurate, Solar Beam needs no charge, nobody can be frozen, and Synthesis, Moonlight and Morning Sun heal 2/3.",   /* 70 Drought */
    "Foes cannot switch out or run away unless they are Flying types, float with Levitate or are otherwise off the ground. Out of battle: while it leads your party, wild Pokemon show up twice as often.",   /* 71 Arena Trap */
    "It cannot fall asleep. Out of battle: while it leads your party, higher-level wild Pokemon show up more often.",   /* 72 Vital Spirit */
    "Other Pokemon cannot lower its stats with moves or abilities. Out of battle: while it leads your party, wild Pokemon show up half as often.",   /* 73 White Smoke */
    "Doubles its Attack stat for physical moves.",   /* 74 Pure Power */
    "Critical hits can never land on it.",   /* 75 Shell Armor */
    "While it is on the field, weather has no effect on anyone, the same as Cloud Nine. The weather itself carries on.",   /* 76 Air Lock */
    "While it is confused its evasion rises, so foes hit it 50% less often.",   /* 77 Tangled Feet */
    "Electric moves do no damage to it. Instead its Speed rises by one stage.",   /* 78 Motor Drive */
    "Its attacks do 25% more damage to a foe of the same gender and 25% less to a foe of the opposite gender. Genderless foes are not affected.",   /* 79 Rivalry */
    "Its Speed rises by one stage each time it flinches.",   /* 80 Steadfast */
    "In hail its evasion rises (foes hit it 20% less often) and it takes no hail damage. Out of battle: halves wild encounters while hail falls.",   /* 81 Snow Cloak */
    "The Berries that normally wait for 1/4 HP (Figy, Wiki, Mago, Aguav, Iapapa and the stat Berries) are eaten at 1/2 HP instead.",   /* 82 Gluttony */
    "Its Attack goes straight to the maximum (+6) whenever a critical hit lands on it.",   /* 83 Anger Point */
    "Its Speed doubles after its held item is used up or knocked away (a Berry eaten, Thief, Knock Off, Fling).",   /* 84 Unburden */
    "Fire moves do only half damage to it, and a burn hurts it for only 1/16 instead of 1/8 each turn.",   /* 85 Heatproof */
    "Stat changes count double on it: +1 acts as +2, -1 acts as -2. This applies to boosts and drops alike.",   /* 86 Simple */
    "Rain restores 1/8 of its max HP each turn and Water moves heal it 1/4 instead of hurting. Sun costs it 1/8 each turn and Fire moves do 25% more damage.",   /* 87 Dry Skin */
    "When it enters battle, it compares the foes' Defense and Special Defense. If Defense is lower its Attack rises one stage, otherwise its Sp. Atk does.",   /* 88 Download */
    "Punching moves (Mach Punch, Fire Punch, Thunderpunch, Drain Punch...) do 20% more damage.",   /* 89 Iron Fist */
    "While poisoned (including Toxic) it recovers 1/8 of its max HP each turn instead of losing it.",   /* 90 Poison Heal */
    "Its same-type attack bonus is x2 instead of x1.5.",   /* 91 Adaptability */
    "Multi-hit moves such as Fury Swipes, Bullet Seed or Icicle Spear always hit the maximum five times.",   /* 92 Skill Link */
    "In rain its status problems are cured at the end of every turn.",   /* 93 Hydration */
    "In harsh sunlight its Sp. Atk is +50%, but it loses 1/8 of its max HP every turn.",   /* 94 Solar Power */
    "When it has a status problem, its Speed is +50%, and paralysis no longer cuts its Speed. Out of battle: while it leads your party, wild Pokemon show up half as often.",   /* 95 Quick Feet */
    "All its moves become Normal type. Ghost types are immune to them, Steel and Rock types resist them, and no move gets a same-type bonus unless the user is Normal.",   /* 96 Normalize */
    "When its critical hits land, they do triple damage instead of double.",   /* 97 Sniper */
    "It takes damage only from attacks. Poison, burn, sandstorm, hail, Leech Seed, Spikes, Stealth Rock, curses, recoil and Life Orb damage do nothing to it.",   /* 98 Magic Guard */
    "Its moves never miss, and moves aimed at it never miss either. Out of battle: while it leads your party, wild Pokemon show up more often.",   /* 99 No Guard */
    "It always moves last among Pokemon using moves of the same priority.",   /* 100 Stall */
    "Its moves with 60 or less base power do 50% more damage.",   /* 101 Technician */
    "In harsh sunlight it cannot get a status problem such as sleep, poison or burn.",   /* 102 Leaf Guard */
    "It cannot use its held item: Berries, Leftovers, Life Orb and most other items have no effect.",   /* 103 Klutz */
    "Its moves ignore abilities that would block or weaken them, such as Levitate, Wonder Guard, Sturdy, Thick Fat or Volt Absorb.",   /* 104 Mold Breaker */
    "Its critical-hit stage is one higher than normal, so its critical hits happen more often.",   /* 105 Super Luck */
    "If a contact move knocks it out, the attacker loses 1/4 of its max HP. Damp stops this.",   /* 106 Aftermath */
    "When it enters battle, it shivers if any foe knows a super effective move or a one-hit KO move. It does not say which one.",   /* 107 Anticipation */
    "When it enters battle, it reveals the strongest move of the foes, judged by power. If several tie, one is picked at random.",   /* 108 Forewarn */
    "It ignores foes' stat changes: their Attack, Defense, Sp. Atk, Sp. Def, accuracy and evasion boosts and drops do not count when it attacks or is attacked.",   /* 109 Unaware */
    "Its not very effective moves do double damage, so they hit as if they were normally effective.",   /* 110 Tinted Lens */
    "Super effective moves do 25% less damage to it. Mold Breaker ignores this.",   /* 111 Filter */
    "For its first five turns in battle, its Attack and Speed are halved. This starts again every time it switches in.",   /* 112 Slow Start */
    "Its Normal and Fighting moves can hit Ghost types.",   /* 113 Scrappy */
    "In double battles it draws every single-target Water move to itself. It takes normal damage from them.",   /* 114 Storm Drain */
    "It recovers 1/16 of its max HP at the end of every turn in hail, and takes no hail damage.",   /* 115 Ice Body */
    "Super effective moves do 25% less damage to it. Mold Breaker ignores this.",   /* 116 Solid Rock */
    "Brings hail as soon as it enters battle, until another weather replaces it. Hail hurts everything for 1/16 max HP each turn except Ice types, and Blizzard cannot miss.",   /* 117 Snow Warning */
    "After a battle, it may pick up Honey if it holds nothing. The chance is 5% at levels 1 to 10 and grows by 5% every 10 levels.",   /* 118 Honey Gather */
    "When it enters battle, it shows what item each foe is holding.",   /* 119 Frisk */
    "Moves that hurt the user, such as Double-Edge, Brave Bird or High Jump Kick, do 20% more damage. Struggle is not included.",   /* 120 Reckless */
    "Arceus only. Its type and form change to match the Plate it holds. The ability cannot be copied, swapped or switched off.",   /* 121 Multitype */
    "Cherrim only. In harsh sunlight it changes to Sunshine Form, and its Attack and Sp. Def (and its partner's, in doubles) are +50%.",   /* 122 Flower Gift */
    "Sleeping foes lose 1/8 of their max HP at the end of every turn. It affects every foe on the field.",   /* 123 Bad Dreams */
};
static const char *abilityNote(int id) { return id > 0 && id <= ABNOTE_N ? abNote[id] : ""; }
#endif
