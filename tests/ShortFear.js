// DRGTestKit solo sandbox. Keep natural recovery separate from the lethal timing experiment.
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
    const timedTrials = 32;
    for (let i = 0; i < timedTrials + 8; ++i) {
        const natural = i >= timedTrials;
        const direct = i >= timedTrials + 6;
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
        const delay = natural ? null : (i % 8 < 2 ? 300 : 50);
        const result = {i, source: direct ? 'Server_FearTarget' : name(source), delay};
        const start = guard(() => {
            if (direct) call(gun, 'Server_FearTarget', x);
            else hit(source);
            return now();
        });
        await until(() => {
            const elapsed = now() - start;
            if (!CallFunction(health, 'IsAlive')) throw Error('Unexpected early death');
            const pawnFlag = get(x, 'IsFleeing');
            const boardFlag = CallFunction(board, 'GetValueAsBool', 'IsFleeing');
            const running = tasks.some(t => CallFunction(t, 'IsTaskExecuting'));
            const marked = CallFunction(status, 'IsAfflictedBy', marker);
            if (pawnFlag && boardFlag) result.fear ??= elapsed;
            if (running) {
                result.task ??= elapsed;
                result.lastTask = elapsed;
                if (marked) result.duringTask ??= elapsed;
                if (!pawnFlag || !boardFlag) result.flagMismatch ??= elapsed;
            }
            if (marked) result.icon ??= elapsed;
            if (natural) {
                // The pawn flag can stay set after the task has cleared its blackboard.
                if (running || boardFlag || elapsed < 1500 || elapsed - (result.lastTask ?? 0) < 300) return false;
                result.retained = marked;
                return true;
            }
            if (elapsed < result.delay) return false;
            result.end = elapsed;
            hit(followUp);
            return true;
        }, 'observe fear ' + i, natural ? 18000 : 2000, natural ? 20 : 5);
        if (!natural) {
            await wait(50);
            assert(!name(x) || !CallFunction(health, 'IsAlive'), 'lethal follow-up', i);
        }
        log('trial', result);
        results.push(result);
        await clearGroup(ctx, 'Grunt');
    }
    const fleeing = results.filter(r => r.task != null);
    const natural = fleeing.filter(r => r.delay == null);
    // A lethal hit inside one 100 ms interval can precede the first sample.
    const short = fleeing.filter(r => r.delay === 50 && r.end < 100);
    const missed = fleeing.filter(r => r.duringTask == null && !short.includes(r));
    const falseIcons = results.filter(r => r.fear == null && r.icon != null);
    const retained = results.filter(r => r.retained);
    const flagMismatch = fleeing.filter(r => r.flagMismatch != null);
    log('summary', {natural: natural.length, short: short.length, shortMisses: short.filter(r => r.icon == null).length,
        missed, falseIcons, retained, flagMismatch});
    assert(natural.length > 0 && short.length > 0, 'natural and interrupted fear observed', [natural.length, short.length]);
    assert(!missed.length && !falseIcons.length && !retained.length, 'fear icons follow the AI', {missed, falseIcons, retained});
}
