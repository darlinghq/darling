# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Darling Developers
"""Reader for SDK .tbd v4 files: PyYAML's BaseLoader (every scalar stays a string) plus a !tapi-tbd constructor,
as in tools/classic-gen/gen.py."""


class Fail(Exception):
    """Something the generator cannot emit or ingest yet; always fatal."""


def parse(text):
    """Returns a list with one dict per YAML document."""
    import yaml  # imported here so `stubgen.py check` runs where PyYAML is missing

    class Loader(yaml.BaseLoader):
        pass

    def plain(loader, node):
        if not node.tag.startswith("tag:yaml.org,2002:"):
            raise Fail("unsupported YAML tag %r (only !tapi-tbd, version 4)" % node.tag)
        if isinstance(node, yaml.MappingNode):
            return loader.construct_mapping(node, deep=True)
        if isinstance(node, yaml.SequenceNode):
            return loader.construct_sequence(node, deep=True)
        return loader.construct_scalar(node)

    Loader.add_constructor("!tapi-tbd", lambda loader, node: loader.construct_mapping(node, deep=True))
    Loader.add_constructor(None, plain)
    try:
        return list(yaml.load_all(text, Loader=Loader))
    except yaml.YAMLError as e:
        raise Fail("not valid YAML: %s" % e)
