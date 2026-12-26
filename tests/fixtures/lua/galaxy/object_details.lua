local function rejects(operation)
  assert(not pcall(operation), "unexpected write or invalid reference accepted")
end

local prior_colony, prior_design, prior_freight
events.on("game.initialized", function()
  local player, other = game.players:get(0), game.players:get(1)
  local ship = game.ships:get(prior_design and 4 or 0)
  if prior_colony then
    assert(not prior_colony.valid and not prior_design.valid)
    assert(prior_design ~= ship.design and ship.design.valid)
    rejects(function() return prior_colony.owner end)
    rejects(function() return prior_design.cost end)
    assert(prior_freight[1].eta == 7 and not prior_freight[1].source_colony.valid)
    assert(player.home_planet.colony == nil and #game.colonies:all() == 0)
    assert(ship.leader == nil and game.leaders:get(0).ship == nil)
    assert(game.leaders:get(1).system == nil)
    rejects(function() return player.freighted_pop end)
    return
  end

  assert(player.ruler == "Émilie" and player.race_name == "Nova" and player.race_id == 3)
  assert(other.ruler == string.rep("X", 20) and other.race_name == "Adjacent")
  assert(player:spy_count(other) == 5 and other:spy_count(player) == 2)
  rejects(function() player:spy_count(1) end)
  rejects(function() player.ruler = "Other" end)
  local colony = game.colonies:get(0)
  assert(colony.valid and colony.kind == "colony" and colony.id == 0)
  assert(colony.owner == player and colony.planet == player.home_planet)
  assert(colony.planet.colony == colony and colony == game.colonies:all()[1])
  assert(game.colonies:get(-1) == nil and game.colonies:get(65536) == nil)
  assert(not colony.is_outpost and colony.population == 4 and colony.morale == -5)
  assert(colony.industry == 13 and colony.industry_upkeep == 2)
  assert(colony.food2_per_farmer == 7 and colony.industry_per_worker == 5 and colony.research_per_scientist == 4)
  rejects(function() colony.population = 8 end)
  local freight = player.freighted_pop
  assert(#freight == 2 and #other.freighted_pop == 0)
  local count = 0
  for i, record in ipairs(freight) do
    assert(record.destination_planet == player.home_planet)
    assert(record.race_id == 3 and record.eta == 7 and record.job == 2)
    count = i
  end
  assert(count == 2 and freight[1].source_colony == colony and freight[1].source_colony_id == 0)
  assert(freight[2].source_colony == nil and freight[2].source_colony_id == nil)
  rejects(function() freight[1].eta = 0 end)
  rejects(function() freight[1] = nil end)

  local origin, target = game.systems:get(0), game.systems:get(1)
  assert(ship.status == defines.ship_status.in_transit and ship.system == nil)
  assert(ship.destination == target and ship.turns_left == 8 and ship.travelling_speed == 6)
  local departing = game.ships:get(1)
  assert(departing.status == defines.ship_status.departing and departing.system == origin)
  assert(departing.destination == target and departing.leader == nil)
  assert(game.ships:get(2).destination == nil)
  assert(game.ships:get(3).destination == origin and game.ships:get(3).system == origin)
  assert(ship.crew_quality == 2 and ship.crew_experience == 50000)
  assert(ship.shield_damage_percent == 11 and ship.drive_damage_percent == 22)
  assert(ship.computer_damage == 3 and ship.armor_damage == 450 and ship.structural_damage == 321)
  assert(ship.uses_jumpgate and ship.just_built and ship.mission == 4)
  local specials = defines.ship_special
  local damage = ship.damaged_specials
  assert(damage[0] == nil and damage[specials.regeneration] and not damage[specials.battle_pods])
  local design = ship.design
  assert(design == ship.design and design ~= ship and design ~= departing.design)
  assert(design.valid and design.kind == "ship_design" and design.name == "Test")
  assert(design.ship_type == 0 and design.size == 4 and design.picture == 7)
  assert(design.shield_type == 1 and design.ftl_type == 2 and design.computer_type == 3 and design.armor_type == 4)
  assert(design.speed == 5 and design.combat_speed == 6 and design.previous_owner_id == 1)
  assert(design.cost == 322 and design.date_of_design == 48000)
  assert(design.specials[specials.battle_pods] and design.specials[specials.regeneration])
  local slots = design.weapons
  assert(#slots == 8 and slots[1].type == 0 and slots[8].type == 9)
  assert(slots[8].count == 4 and slots[8].current_count == 3 and slots[8].ammo == 2)
  assert(slots[8].modifications == 32768 and slots[8].firing_arc == 1)
  rejects(function() ship.destination = origin end)
  rejects(function() damage[1] = true end)
  rejects(function() design.cost = 0 end)
  rejects(function() slots[8].count = 0 end)
  rejects(function() defines.ship_status.at_star = -1 end)

  local captain, governor = game.leaders:get(0), game.leaders:get(1)
  assert(captain == ship.leader and captain.ship == ship and captain.system == nil)
  assert(captain.type == defines.leader_type.ship and captain.owner == player)
  assert(captain.title == "Pilot" and captain.xp == 42 and captain.level == 3 and captain.picture == 8)
  assert(captain.eta_or_turns_unhired == 2 and captain.status == defines.leader_status.assigned)
  assert(governor.type == defines.leader_type.colony and governor.system == target and governor.ship == nil)
  local offer = game.leaders:get(2)
  assert(offer.owner == nil and offer.ship == nil and offer.eta_or_turns_unhired == 19)
  rejects(function() captain.xp = 0 end)
  rejects(function() defines.leader_type.ship = -1 end)
  prior_colony, prior_design, prior_freight = colony, design, freight
end)
