"""Ставит на карту Lvl_Derevnya открывающуюся дверь (AArleonDoor) вместо неподвижной створки избы.
Запуск: UnrealEditor-Cmd.exe Arleon.uproject -ExecutePythonScript=".../Tools/PlaceIzbaDoor.py" или Tools -> Execute Python Script.
Повторный запуск ничего не дублирует."""
import unreal

LEVEL = "/Game/Maps/Lvl_Derevnya"
MESH = "SM_Izba_Door"

les = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
eas = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
if not les.load_level(LEVEL):
    raise RuntimeError("Нет карты " + LEVEL)

actors = eas.get_all_level_actors()
leaves = [a for a in actors if isinstance(a, unreal.StaticMeshActor)
          and a.static_mesh_component.static_mesh and a.static_mesh_component.static_mesh.get_name() == MESH]
doors = [a for a in actors if isinstance(a, unreal.ArleonDoor)]

for leaf in leaves:
    door = eas.spawn_actor_from_class(unreal.ArleonDoor, leaf.get_actor_location(), leaf.get_actor_rotation())
    door.set_actor_scale3d(leaf.get_actor_scale3d())
    door.set_leaf_mesh(leaf.static_mesh_component.static_mesh)
    door.set_actor_label("Izba_Door")
    door.set_folder_path(leaf.get_folder_path())
    door.tags = leaf.tags
    doors.append(door)
    eas.destroy_actor(leaf)

if len(doors) != 1:
    raise RuntimeError(f"Дверей избы на карте: {len(doors)}, ожидалась одна")
if leaves and not les.save_current_level():
    raise RuntimeError("Карта не сохранилась")
unreal.log(f"DVER_OK: {doors[0].get_actor_location()}, заменено створок: {len(leaves)}")
