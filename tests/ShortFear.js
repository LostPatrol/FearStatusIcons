// DRGTestKit, solo sandbox. Exercise two stock damage components without
// setting enemy flags, changing fear factors or calling StartFleeing.
async function scenario(ctx) {
    const {pawn, pc} = ctx.peer;
    const inv = get(pawn, 'InventoryComponent');
    const coil = load('/Game/WeaponsNTools/CoilGun/WPN_CoilGun.WPN_CoilGun_C');
    const drills = load('/Game/WeaponsNTools/Drills/WPN_DoubleDrills.WPN_DoubleDrills_C');
    const trail = load('/Game/WeaponsNTools/CoilGun/Upgrades/UPG_Coilgun_C_FearTrail.UPG_Coilgun_C_FearTrail', 'CombinedUpgrade');
    call(trail, 'EquipUpgrade', coil, call(pawn, 'GetPlayerState'));
    const gun = call(inv, 'GetOrCreateUnlistedItem', coil);
    const tool = call(inv, 'GetOrCreateUnlistedItem', drills);
    const damage = StaticFindObject('/Script/FSD.DamageComponent');
    const part = (item, id) => call(item, 'K2_GetComponentsByClass', damage)
        .find(c => name(c).endsWith('.' + id));
    const sources = [part(gun, 'ShotwaveDamage'), part(tool, 'Damage')];
    const followUp = part(gun, 'NormalDamage');
    const marker = StaticFindObject('/Game/FearStatusIcons/PAF_FearStatusIcons.PAF_FearStatusIcons');
    assert(name(marker) && name(followUp), 'fear asset and follow-up hit', [name(marker), name(followUp)]);
    for (const source of sources) {
        assert(name(source) && get(source, 'FearFactor') > 0, 'stock fear enabled', name(source));
    }

    const results = [];
    for (let i = 0; i < 32; ++i) {
        const source = sources[i % sources.length];
        await place(ctx, {type: 'Grunt', at: [550, 0, 120], ai: true});
        const x = ctx.groups.Grunt[0];
        const ai = call(x, 'GetController');
        const board = get(ai, 'Blackboard');
        const health = call(x, 'GetHealthComponent');
        const status = call(x, 'GetComponentByClass', StaticFindObject('/Script/FSD.PawnAfflictionComponent'));
        const body = call(x, 'GetComponentByClass', StaticFindObject('/Script/Engine.PrimitiveComponent'));
        const brain = name(get(ai, 'BrainComponent')).split(' ')[1];
        const tasks = (FindAllOf('TSK_FleeFrom_C') || []).filter(t => name(t)?.includes(brain + '.'));
        assert(tasks.length && !get(x, 'IsFleeing') && !call(status, 'IsAfflictedBy', marker), 'fresh target', i);
        const hit = c => call(c, 'DamageTarget', x, CallFunction(x, 'K2_GetActorLocation'), body, null, -1);
        const now = () => Math.round(CallFunction(statics, 'GetTimeSeconds', pc) * 1000);
        const result = {i, source: name(source), delay: i % 8 < 2 ? 300 : 50};
        const start = guard(() => { hit(source); return now(); });
        // Vary only the time of the lethal follow-up. A failed roll is a negative control.
        await until(() => {
            const elapsed = now() - start;
            if (!CallFunction(health, 'IsAlive')) throw Error('Unexpected early death');
            if (get(x, 'IsFleeing') && CallFunction(board, 'GetValueAsBool', 'IsFleeing')) {
                result.fear ??= elapsed;
            }
            if (tasks.some(t => CallFunction(t, 'IsTaskExecuting'))) result.task ??= elapsed;
            if (CallFunction(status, 'IsAfflictedBy', marker)) result.icon ??= elapsed;
            if (elapsed < result.delay) return false;
            result.end = elapsed;
            hit(followUp);
            return true;
        }, 'observe fear before follow-up', 2000, 5);
        await wait(50);
        assert(!name(x) || !CallFunction(health, 'IsAlive'), 'lethal follow-up', i);
        log('trial', result);
        results.push(result);
        await clearGroup(ctx, 'Grunt');
    }
    const fleeing = results.filter(r => r.task != null);
    const missed = fleeing.filter(r => r.icon == null);
    const falseIcons = results.filter(r => r.fear == null && r.icon != null);
    const short = fleeing.filter(r => r.end <= 80);
    log('summary', {trials: results.length, fleeing: fleeing.length, short: short.length, missed, falseIcons});
    assert(short.length > 0, 'at least one short escape', short.length);
    assert(!missed.length && !falseIcons.length, 'fear icons match native fear', {missed, falseIcons});
}
