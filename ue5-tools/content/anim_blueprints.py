"""Bot: Animation Blueprints as text: each graph's nodes, their settings and what their pins connect to."""
import unreal

import content_source

LIBRARY = unreal.BlueprintEditorLibrary
INPUT = unreal.EdGraphPinDirection.EGPD_INPUT
OUTPUT = unreal.EdGraphPinDirection.EGPD_OUTPUT


def _editor(graph):
    return unreal.BlueprintGraphEditor.get_graph_editor(graph)


def _create_node(graph, node):
    x, y = map(int, node["position"])
    created = _editor(graph).create_node_from_name(node["type"], unreal.Vector2D(x, y), [])
    if not created:
        raise RuntimeError(f"{graph.get_name()}: can't create {node['type']}")
    created.set_node_pos(unreal.IntPoint(x, y))
    return created


def _pins(node, direction):
    return {str(pin.get_pin_name()): pin for pin in node.list_all_pins() if pin.get_pin_direction() == direction}


def _settings(node):
    try:
        return node.get_editor_property("node").export_text()
    except Exception:  # Bot: Only animation nodes have a node struct.
        return None


def _describe_graph(graph):
    nodes = list(_editor(graph).list_all_nodes())
    index = {node: i for i, node in enumerate(nodes)}
    described = []
    for node in nodes:
        position = node.get_node_pos()
        links = {name: [[index[source.get_owning_node()], str(source.get_pin_name())] for source in pin.list_connected_pins()]
                 for name, pin in _pins(node, INPUT).items() if pin.list_connected_pins()}
        described.append({"class": node.get_class().get_name(), "type": _editor(graph).get_creation_name_for_node(node),
                          "position": [position.x, position.y], "settings": _settings(node), "links": links})
    return described


def describe(blueprint):
    return {"parent": blueprint.get_blueprint_parent_class().get_path_name(),
            "skeleton": content_source.path_of(blueprint.get_editor_property("target_skeleton")),
            "graphs": {graph.get_name(): _describe_graph(graph) for graph in LIBRARY.list_graphs(blueprint)}}


def _build_graph(graph, described):
    defaults = list(_editor(graph).list_all_nodes())
    built = []
    for node in described:
        match = next((x for x in defaults if x.get_class().get_name() == node["class"]), None)
        if match:
            defaults.remove(match)
        else:
            match = _create_node(graph, node)
        if node["settings"] is not None:
            settings = match.get_editor_property("node")
            settings.import_text(node["settings"])
            match.set_editor_property("node", settings)
        built.append(match)
    _editor(graph).remove_nodes(defaults)
    for target, node in zip(built, described):
        for name, links in node["links"].items():
            pin = _pins(target, INPUT)[name]
            for source_index, source_name in links:
                source = _pins(built[source_index], OUTPUT)[source_name]
                if pin not in source.list_connected_pins() and not source.try_create_connection(pin):
                    raise RuntimeError(f"{graph.get_name()}: can't connect {source_name} to {name}")


def generate(asset_path, text):
    factory = unreal.AnimBlueprintFactory()
    factory.set_editor_property("parent_class", unreal.load_class(None, text["parent"]))
    if text["skeleton"]:
        factory.set_editor_property("target_skeleton", content_source.load(text["skeleton"]))
    else:
        factory.set_editor_property("template", True)
    blueprint = content_source.create(asset_path, unreal.AnimBlueprint, factory)
    graphs = {graph.get_name(): graph for graph in LIBRARY.list_graphs(blueprint)}
    for name, described in text["graphs"].items():
        _build_graph(graphs[name], described)
    LIBRARY.compile_blueprint(blueprint)
    content_source.save(blueprint)
    return blueprint
