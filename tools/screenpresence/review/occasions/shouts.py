# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Screen Presence contributors
"""The topics of the game that aren't talk: what has happened when a robot shouts one of their lines."""
from __future__ import annotations

SHOUTS = {
    "PLAYERTHROWGRENADE": "You throw a grenade",
    "PLAYERFIREWEAPON": "You fire a gun near him",
    "PLAYERLAYMINE": "You lay a mine",
    "PLAYERINIRONSITES": "You aim at him",
    "Attack": "He attacks",
    "PowerAttack": "He strikes hard",
    "Hit": "He is hit",
    "Death": "He is destroyed",
    "Flee": "He runs away",
    "Steal": "You steal from him",
    "AcceptYield": "You give up",
    "Assault": "You hit someone",
    "Murder": "You kill someone",
    "MurderNoCrime": "Someone is killed",
    "FireExplosive": "He fires an explosive",
    "AvoidThreat": "He dodges",
    "NormalToCombat": "A fight starts",
    "GuardTrespass": "You are trespassing",
    "AlertToCombat": "He finds an enemy",
    "NormalToAlert": "He hears something",
    "AlertToNormal": "It was nothing",
    "CombatToNormal": "The fight is over",
    "CombatToLost": "He loses sight of an enemy",
    "LostToNormal": "He gives up looking",
    "LostToCombat": "He finds them again",
    "AlertIdle": "He is on guard",
    "LostIdle": "He is looking for an enemy",
    "ObserveCombat": "He watches a fight",
    "DeathResponse": "Someone dies",
    "StartCombatResponse": "He joins a fight",
}
