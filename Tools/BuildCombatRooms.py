# Arleon — строит на Lvl_Combat тестовые комнаты: две арены и комнату с паркуром и врагами.
# Запуск в редакторе: Tools > Execute Python Script, или без окна:
#   UnrealEditor-Cmd.exe Arleon.uproject -ExecutePythonScript="C:/GitRepo/Arleon/Tools/BuildCombatRooms.py" -unattended -nosplash -nullrhi -DDC-ForceMemoryCache
# Комнаты стоят отдельно от старой карты (там стены и лава): попасть в них — F2–F4, вернуться к старту — F1.
# Скрипт можно запускать повторно: старые комнаты (тег ArleonTestRoom) удаляются и строятся заново.
# Все актёры лежат в папке ArleonTestRooms в World Outliner, их можно двигать руками.

import unreal

MAP = "/Game/Variant_Combat/Lvl_Combat"
TAG = "ArleonTestRoom"
ROOM = 2000.0      # сторона комнаты, см
WALL_H = 400.0
WALL_T = 40.0
DOOR = 400.0

CUBE = unreal.load_asset("/Engine/BasicShapes/Cube")
CYL = unreal.load_asset("/Engine/BasicShapes/Cylinder")
BASE_MAT = unreal.load_asset("/Engine/BasicShapes/BasicShapeMaterial")
ENEMY = unreal.EditorAssetLibrary.load_blueprint_class("/Game/Variant_Combat/Blueprints/AI/BP_CombatEnemy")
DUMMY = unreal.EditorAssetLibrary.load_blueprint_class("/Game/Variant_Combat/Blueprints/Interactables/BP_CombatDummy")

actors = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
assets = unreal.AssetToolsHelpers.get_asset_tools()


def material(name, color):
    path = "/Game/ArleonTestRooms/" + name
    if unreal.EditorAssetLibrary.does_asset_exist(path):
        mi = unreal.load_asset(path)
    else:
        mi = assets.create_asset(name, "/Game/ArleonTestRooms", unreal.MaterialInstanceConstant, unreal.MaterialInstanceConstantFactoryNew())
        mi.set_editor_property("parent", BASE_MAT)
    unreal.MaterialEditingLibrary.set_material_instance_vector_parameter_value(mi, "Color", unreal.LinearColor(*color))
    unreal.EditorAssetLibrary.save_loaded_asset(mi)
    return mi


def tag(actor, folder, label, extra=()):
    actor.set_editor_property("tags", [unreal.Name(TAG)] + [unreal.Name(t) for t in extra])
    actor.set_folder_path("ArleonTestRooms/" + folder)
    actor.set_actor_label(label)
    return actor


def block(folder, label, center, size, mat, mesh=None, yaw=0.0):
    """Кубик размером size (см), center — центр низа блока."""
    mesh = mesh or CUBE
    loc = unreal.Vector(center[0], center[1], center[2] + size[2] * 0.5)
    a = actors.spawn_actor_from_class(unreal.StaticMeshActor, loc, unreal.Rotator(0.0, 0.0, yaw))
    smc = a.static_mesh_component
    smc.set_static_mesh(mesh)
    smc.set_material(0, mat)
    a.set_actor_scale3d(unreal.Vector(size[0] / 100.0, size[1] / 100.0, size[2] / 100.0))
    return tag(a, folder, label)


def text(folder, label, pos, msg, yaw=180.0):
    a = actors.spawn_actor_from_class(unreal.TextRenderActor, unreal.Vector(*pos), unreal.Rotator(0.0, 0.0, yaw))
    t = a.text_render
    t.set_text(msg)
    t.set_editor_property("world_size", 40.0)
    t.set_editor_property("horizontal_alignment", unreal.HorizTextAligment.EHTA_CENTER)
    t.set_text_render_color(unreal.Color(255, 230, 160, 255))
    return tag(a, folder, label)


def enemy(folder, label, pos, yaw=180.0, weapon="sword"):
    """weapon: sword (меч, ближний бой) или bow (лук, стреляет издалека и стоит на месте)."""
    if not ENEMY:
        return None
    a = actors.spawn_actor_from_class(ENEMY, unreal.Vector(pos[0], pos[1], pos[2] + 100.0), unreal.Rotator(0.0, 0.0, yaw))
    if not a:
        return None
    try:
        comp = a.get_editor_property("enemy_weapon")
        comp.set_editor_property("weapon", unreal.ArleonEnemyWeapon.BOW if weapon == "bow" else unreal.ArleonEnemyWeapon.SWORD)
    except Exception as e:
        unreal.log_warning("Arleon rooms: weapon not set on %s: %s" % (label, e))
    return tag(a, folder, label)


def spawn_point(folder, index, pos, yaw=0.0):
    a = actors.spawn_actor_from_class(unreal.TargetPoint, unreal.Vector(pos[0], pos[1], pos[2] + 100.0), unreal.Rotator(0.0, 0.0, yaw))
    return tag(a, folder, "Spawn_Room%d" % index, ("ArleonRoomSpawn", "Room%d" % index))


def room_walls(folder, cx, cy, z, mat, doors=("-x", "+x")):
    """Четыре стены вокруг (cx, cy) с проёмами в середине указанных сторон."""
    half = ROOM * 0.5
    for side in ("-x", "+x", "-y", "+y"):
        along_x = side in ("-y", "+y")
        sign = -1.0 if side.startswith("-") else 1.0
        wx = cx if along_x else cx + sign * half
        wy = cy + sign * half if along_x else cy
        if side in doors:
            seg = (ROOM - DOOR) * 0.5
            off = DOOR * 0.5 + seg * 0.5
            for k, d in enumerate((-off, off)):
                px, py = (wx + d, wy) if along_x else (wx, wy + d)
                sz = (seg, WALL_T, WALL_H) if along_x else (WALL_T, seg, WALL_H)
                block(folder, "Wall_%s_%d" % (side, k), (px, py, z), sz, mat)
        else:
            sz = (ROOM + WALL_T, WALL_T, WALL_H) if along_x else (WALL_T, ROOM + WALL_T, WALL_H)
            block(folder, "Wall_%s" % side, (wx, wy, z), sz, mat)


def main():
    unreal.EditorLoadingAndSavingUtils.load_map(MAP)

    # 1. Убрать старые комнаты.
    for a in actors.get_all_level_actors():
        if a.actor_has_tag(TAG):
            actors.destroy_actor(a)

    # 2. Где строить: за границей существующей карты по +X, на уровне стартовой точки.
    starts = [a for a in actors.get_all_level_actors() if isinstance(a, unreal.PlayerStart)]
    if not starts:
        raise RuntimeError("На Lvl_Combat нет PlayerStart")
    ps = starts[0].get_actor_location()
    ground = ps.z - 92.0  # низ капсулы героя

    max_x = ps.x
    for a in actors.get_all_level_actors():
        if isinstance(a, unreal.StaticMeshActor) or a.get_class().get_name().startswith("BP_"):
            origin, extent = a.get_actor_bounds(False)
            if extent.x < 15000 and extent.y < 15000:
                max_x = max(max_x, origin.x + extent.x)
    x0 = max_x + 800.0
    y0 = ps.y
    unreal.log("Arleon rooms: PlayerStart %s, ground %.0f, rooms from x=%.0f" % (ps, ground, x0))

    m_floor = material("MI_RoomFloor", (0.18, 0.17, 0.16, 1.0))
    m_wall = material("MI_RoomWall", (0.35, 0.33, 0.3, 1.0))
    m_cover = material("MI_RoomCover", (0.45, 0.3, 0.18, 1.0))
    m_park = material("MI_RoomParkour", (0.2, 0.35, 0.5, 1.0))
    m_high = material("MI_RoomLedge", (0.5, 0.4, 0.2, 1.0))

    # Общий пол под тремя комнатами.
    total = ROOM * 3
    block("Floor", "Floor", (x0 + total * 0.5, y0, ground - 97.0), (total + 200.0, ROOM + 200.0, 100.0), m_floor)
    z = ground + 3.0

    # ---- Комната 1: арена с укрытиями и манекеном ----
    c1 = (x0 + ROOM * 0.5, y0)
    room_walls("Room1_Arena", c1[0], c1[1], z, m_wall)
    for i, (dx, dy) in enumerate(((-400, -500), (300, 450), (450, -300), (-350, 400))):
        block("Room1_Arena", "Cover_%d" % i, (c1[0] + dx, c1[1] + dy, z), (220.0, 80.0, 100.0), m_cover, yaw=30.0 * i)
    for i, (dx, dy, w) in enumerate(((500, 0, "sword"), (600, 400, "sword"), (800, -600, "bow"))):
        enemy("Room1_Arena", "Enemy_%d_%s" % (i, w), (c1[0] + dx, c1[1] + dy, z), weapon=w)
    if DUMMY:
        d = actors.spawn_actor_from_class(DUMMY, unreal.Vector(c1[0] - 600.0, c1[1] - 600.0, z + 100.0), unreal.Rotator(0.0, 0.0, 0.0))
        if d:
            tag(d, "Room1_Arena", "Dummy")
    spawn_point("Room1_Arena", 1, (c1[0] - 800.0, c1[1], z))
    text("Room1_Arena", "Sign", (c1[0] - 950.0, c1[1], z + 330.0), "Арена 1: 2 мечника и лучник. ЛКМ удар, ПКМ блок", yaw=180.0)

    # ---- Комната 2: колонны и толпа ----
    c2 = (x0 + ROOM * 1.5, y0)
    room_walls("Room2_Pillars", c2[0], c2[1], z, m_wall)
    for i, (dx, dy) in enumerate(((-400, -400), (-400, 400), (400, -400), (400, 400), (0, 0))):
        block("Room2_Pillars", "Pillar_%d" % i, (c2[0] + dx, c2[1] + dy, z), (120.0, 120.0, WALL_H), m_wall, mesh=CYL)
    for i, (dx, dy, w) in enumerate(((600, 0, "sword"), (300, 600, "sword"), (300, -600, "sword"), (850, 800, "bow"), (850, -800, "bow"))):
        enemy("Room2_Pillars", "Enemy_%d_%s" % (i, w), (c2[0] + dx, c2[1] + dy, z), weapon=w)
    spawn_point("Room2_Pillars", 2, (c2[0] - 800.0, c2[1], z))
    text("Room2_Pillars", "Sign", (c2[0] - 950.0, c2[1], z + 330.0), "Арена 2: 3 мечника, 2 лучника за колоннами", yaw=180.0)

    # ---- Комната 3: паркур и враги ----
    c3 = (x0 + ROOM * 2.5, y0)
    room_walls("Room3_Parkour", c3[0], c3[1], z, m_wall, doors=("-x",))
    f = "Room3_Parkour"
    # Дорожка для перепрыгивания на бегу (y = -600): два низких забора.
    lane = c3[1] - 600.0
    block(f, "Fence_90", (c3[0] - 350.0, lane, z), (20.0, 300.0, 90.0), m_park)
    block(f, "Fence_110", (c3[0] + 200.0, lane, z), (20.0, 300.0, 110.0), m_park)
    text(f, "Sign_Vault", (c3[0] - 700.0, lane, z + 250.0), "Shift + пробел на бегу: перепрыгнуть", yaw=180.0)
    # Перелезть стоя: стенка 120 см и широкий ящик 100 см.
    mid = c3[1]
    block(f, "Wall_120", (c3[0] - 300.0, mid, z), (30.0, 300.0, 120.0), m_park)
    block(f, "Crate_100", (c3[0] + 150.0, mid, z), (250.0, 250.0, 100.0), m_cover)
    text(f, "Sign_Climb", (c3[0] - 700.0, mid, z + 250.0), "Подойди, держи W и пробел: перелезть / залезть", yaw=180.0)
    # Уступы (y = +550): 2 м, потом ещё 2 м, наверху враг.
    up = c3[1] + 550.0
    block(f, "Ledge_200", (c3[0] - 200.0, up, z), (400.0, 400.0, 200.0), m_high)
    block(f, "Ledge_400", (c3[0] + 250.0, up + 100.0, z), (500.0, 500.0, 400.0), m_high)
    block(f, "Step_130", (c3[0] - 550.0, up - 100.0, z), (150.0, 150.0, 130.0), m_cover)
    text(f, "Sign_Ledge", (c3[0] - 700.0, up, z + 330.0), "Вскарабкайся: уступы 1,3 м, 2 м и ещё 2 м", yaw=180.0)
    enemy(f, "Enemy_Ledge_bow", (c3[0] + 300.0, up + 100.0, z + 400.0), weapon="bow")
    enemy(f, "Enemy_Crate_bow", (c3[0] + 150.0, mid, z + 100.0), weapon="bow")
    enemy(f, "Enemy_Floor_A_sword", (c3[0] + 700.0, lane, z))
    enemy(f, "Enemy_Floor_B_sword", (c3[0] + 700.0, mid + 200.0, z))
    spawn_point(f, 3, (c3[0] - 850.0, c3[1], z))

    # 4. Навигация для врагов (сетка строится во время игры: RuntimeGeneration=Dynamic).
    nav_center = unreal.Vector(x0 + total * 0.5, y0, ground + 200.0)
    nav = actors.spawn_actor_from_class(unreal.NavMeshBoundsVolume, nav_center, unreal.Rotator(0.0, 0.0, 0.0))
    if nav:
        # Объём по умолчанию 200 см: растягиваем масштабом.
        nav.set_actor_scale3d(unreal.Vector((total + 1000.0) / 200.0, (ROOM + 1000.0) / 200.0, 1200.0 / 200.0))
        tag(nav, "Nav", "NavBounds_Rooms")

    unreal.EditorLoadingAndSavingUtils.save_dirty_packages(True, True)
    unreal.log("Arleon rooms: built and saved")


main()
