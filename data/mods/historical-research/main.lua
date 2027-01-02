services.register("research_choices", 1, function(context)
    if context.field_status ~= "completed" then return nil end

    local player = game.players:get(context.player_id)
    if not player.is_human or player:has_trait("creative") or
        player:has_trait("uncreative") then
        return nil
    end

    local field = game.technology.fields:get(context.field_id)
    local choices = {}
    for _, application in ipairs(field.applications:all()) do
        if player.technologies:is_available(application.id) then
            choices[#choices + 1] = {
                kind = "research_application",
                application_id = application.id,
                base_cost = field.cost,
            }
        end
    end

    return { choices = choices }
end)
