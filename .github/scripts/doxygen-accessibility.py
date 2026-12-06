#!/usr/bin/env python3
# Copyright (c) International Color Consortium.
# SPDX-License-Identifier: BSD-3-Clause

"""Name Doxygen diagrams and make their disclosure and SVG controls keyboard accessible."""

import argparse
from dataclasses import dataclass, field
from functools import lru_cache
from html import escape
from html.parser import HTMLParser
from pathlib import Path
import re
import sys
from urllib.parse import unquote, urlsplit
from xml.etree import ElementTree

from doxygen_svg_keyboard import process_svg_keyboard


@dataclass
class Figure:
    caption: list[str] = field(default_factory=list)


@dataclass
class Target:
    offset: int
    tag: str
    attr: str
    source: str
    figure: Figure | None
    overload: str
    panel_id: str | None


@dataclass
class Button:
    start: int
    tag: str
    attrs: dict


@dataclass
class GraphHeader:
    start: int
    tag: str
    click: str
    end: int | None = None
    buttons: list[Button] = field(default_factory=list)
    label: list[str] = field(default_factory=list)


@dataclass
class Div:
    figure: Figure | None = None
    caption: bool = False
    header: GraphHeader | None = None
    panel: tuple[str, bool] | None = None


class Visuals(HTMLParser):
    """Associate each visual with the caption inside its own Doxygen wrapper."""

    def __init__(self, source):
        super().__init__()
        self.line_starts = [0] + [m.end() for m in re.finditer("\n", source)]
        self.divs = []
        self.targets = []
        self.headers = {}
        self.graph_panels = {}
        self.call_names = {}
        self.frames = 0
        self.images = 0
        self.page_title = ""
        self.overload = ""
        self.capture = None
        self.feed(source)
        self.close()

    def source_offset(self):
        line, column = self.getpos()
        return self.line_starts[line - 1] + column

    def handle_starttag(self, tag, attrs):
        attrs = dict(attrs)
        parent = self.divs[-1] if self.divs else Div()
        if tag == "title":
            self.capture = "title"
        elif tag == "h2":
            self.overload = ""
        elif tag == "span" and "overload" in (attrs.get("class") or "").split():
            self.capture = "span"
        if tag == "div":
            classes = (attrs.get("class") or "").split()
            div = Div(parent.figure, parent.caption, panel=parent.panel)
            if "image" in classes or "dotgraph" in classes:
                div.figure, div.caption = Figure(), False
            div.caption |= "caption" in classes
            element_id = attrs.get("id") or ""
            if "dynheader" in classes and re.fullmatch(r"dynsection-\d+", element_id):
                div.header = GraphHeader(self.source_offset(), self.get_starttag_text(), attrs.get("onclick") or "")
                self.headers[element_id] = div.header
            if "dyncontent" in classes and re.fullmatch(r"dynsection-\d+-content", element_id):
                hidden = re.search(r"(?:^|;)\s*display\s*:\s*none\s*(?:;|$)",
                                   attrs.get("style") or "", re.IGNORECASE)
                div.panel = (element_id, not hidden and "hidden" not in classes)
            self.divs.append(div)
            return

        if tag == "button" and parent.header:
            parent.header.buttons.append(Button(self.source_offset(), self.get_starttag_text(), attrs))
        src = attrs.get("src") or ""
        panel_id = None
        if tag == "iframe" and urlsplit(src).path.lower().endswith(".svg"):
            if parent.panel:
                panel_id, expanded = parent.panel
                self.graph_panels[panel_id] = expanded
                if urlsplit(src).path.lower().endswith(("_cgraph.svg", "_icgraph.svg")):
                    self.call_names[panel_id] = (attrs.get("title") or "").strip()
            self.frames += 1
            name = "title"
        elif tag == "img" and parent.figure is not None and not parent.caption:
            self.images += 1
            name = "alt"
        else:
            return
        if not (attrs.get(name) or "").strip():
            self.targets.append(Target(self.source_offset(), self.get_starttag_text(),
                                       name, src, parent.figure, self.overload, panel_id))

    def handle_endtag(self, tag):
        if tag == self.capture:
            self.capture = None
        if tag == "div" and self.divs:
            header = self.divs.pop().header
            if header:
                header.end = self.source_offset()

    def handle_data(self, data):
        if self.capture == "title":
            self.page_title += data
        elif self.capture == "span":
            self.overload += data
        if self.divs:
            parent = self.divs[-1]
            if parent.figure is not None and parent.caption:
                parent.figure.caption.append(data)
            if parent.header:
                parent.header.label.append(data)


GRAPH_TYPES = {
    "_icgraph.svg": "Caller graph for",
    "_cgraph.svg": "Call graph for",
    "__coll__graph.svg": "Collaboration diagram for",
    "__inherit__graph.svg": "Inheritance diagram for",
    "__dep__incl.svg": "Included-by graph for",
    "__incl.svg": "Include dependency graph for",
    "_dep.svg": "Directory dependency graph for",
}
SVG = "{http://www.w3.org/2000/svg}"


@lru_cache(maxsize=512)
def graph_name(path):
    if path.name == "graph_legend.svg":
        return "Graph legend"
    root = ElementTree.parse(path).getroot()
    graph = root.find(f".//{SVG}g[@class='graph']")
    if graph is None:
        graph = root.find(f".//{SVG}svg[@id='graph']/{SVG}g[@id='viewport']")
    if graph is None:
        return (root.findtext(f"{SVG}title") or "").strip()
    if path.name.startswith("inherit_graph_"):
        node = graph.find(f".//{SVG}g[@class='node']")
        if node is None:
            return ""
        label = " ".join("".join(t.itertext()).strip()
                         for t in node.iter(f"{SVG}text")).strip()
        return f"Class hierarchy for {label}" if label else ""
    subject = (graph.findtext(f"{SVG}title") or "").strip()
    for suffix, description in GRAPH_TYPES.items():
        if path.name.endswith(suffix) and subject:
            return f"{description} {subject}"
    return ""


def accessible_name(target, page, root, page_title):
    if target.figure is not None:
        caption = " ".join("".join(target.figure.caption).split())
        if caption:
            return caption
    if target.attr == "title":
        url = urlsplit(target.source)
        if not url.scheme and not url.netloc:
            path = (page.parent / unquote(url.path)).resolve()
            if path.is_relative_to(root) and path.is_file():
                name = graph_name(path)
                if name and path.name.endswith(("_cgraph.svg", "_icgraph.svg")):
                    owner = re.fullmatch(r"iccDEV: (.+) (Class|Struct|File|Interface|Protocol|Union|Category) Reference",
                                         page_title.strip())
                    if owner:
                        name += f" in {owner[1]}"
                    if target.overload.strip():
                        name += " " + target.overload.strip()
                return name
    return ""


# Walk complete attributes so words such as "alt" inside another value are
# never edited. Keep quoting, whitespace and all other markup byte-for-byte.
ATTRIBUTE = re.compile(r"""([^\s=/>]+)(?:\s*=\s*(?:"[^"]*"|'[^']*'|[^\s>]+))?""")


STOCK_TOGGLE = "return dynsection.toggleVisibility(this)"
# A closing panel is still :visible until slideUp finishes. Complete any
# pending transition on this panel so a second click reverses the first.
BUTTON_TOGGLE = ("const panel = $('#' + this.getAttribute('aria-controls')).stop(true, true); "
                 "this.setAttribute('aria-expanded', !panel.is(':visible')); "
                 "return dynsection.toggleVisibility(this.parentElement)")
# Doxygen 1.18 delegates clicks on .dynheader to the document. Handle only
# this button's click and use the native toggle with a synchronous slide, so
# pending close timers cannot hide a panel that the user has reopened.
DELEGATED_TOGGLE = ("event.stopPropagation(); "
                    "const panel = document.getElementById(this.getAttribute('aria-controls')); "
                    "dynsection.toggleVisibility.call({slide(el, from, to) { "
                    "el.style.display = to === '0px' ? 'none' : 'block'; }}, this.parentElement); "
                    "this.setAttribute('aria-expanded', panel.offsetParent !== null)")
BUTTON_STYLE = ("display:block;width:100%;background:transparent;border:0;padding:0;"
                "font:inherit;color:inherit;text-align:inherit;cursor:inherit")


def disclosure_edits(visuals, check):
    edits, failures = [], []
    for section_id, header in visuals.headers.items():
        panel = section_id + "-content"
        if panel not in visuals.graph_panels and any(b.attrs.get("onclick") in (BUTTON_TOGGLE, DELEGATED_TOGGLE)
                                                     for b in header.buttons):
            failures.append(panel)
    for panel, expanded in visuals.graph_panels.items():
        header = visuals.headers.get(panel.removesuffix("-content"))
        if not header or header.end is None:
            failures.append(panel)
            continue
        click = header.click.rstrip(";").strip()
        legacy = click == STOCK_TOGGLE or any(b.attrs.get("onclick") == BUTTON_TOGGLE for b in header.buttons)
        expected = {"type": "button", "aria-controls": panel,
                    "aria-expanded": str(expanded).lower(), "onclick": BUTTON_TOGGLE if legacy else DELEGATED_TOGGLE}
        visible = " ".join("".join(header.label).split())
        frame = visuals.call_names.get(panel)
        label = ""
        if frame and visible in ("Here is the call graph for this function:", "Here is the caller graph for this function:"):
            subject = frame.removeprefix("Call graph for ").removeprefix("Caller graph for ")
            label = f"{visible} {subject}"
        if len(header.buttons) == 1 and not click:
            button = header.buttons[0]
            if (all(button.attrs.get(key) == value for key, value in expected.items())
                    and button.attrs.get("tabindex", "0") == "0" and "disabled" not in button.attrs
                    and "hidden" not in button.attrs):
                if not label or button.attrs.get("aria-label") == label:
                    continue
                if not check:
                    replacement = named_tag(button.tag, "aria-label", label)
                    edits.append((button.start, button.start + len(button.tag), replacement))
                    continue
        if check or header.buttons or click not in ("", STOCK_TOGGLE):
            failures.append(panel)
            continue
        # Keep div.dynheader for Doxygen's style. Only the native button is
        # interactive, so pointer, Enter and Space all use a single click.
        tag = header.tag
        for match in ATTRIBUTE.finditer(tag, len("<div")):
            if match[1].lower() == "onclick":
                tag = tag[:match.start()] + tag[match.end():]
                break
        if label:
            expected["aria-label"] = label
        attrs = " ".join(f'{key}="{escape(value, quote=True)}"' for key, value in expected.items())
        button = f'<button {attrs} style="{BUTTON_STYLE}">'
        edits.append((header.start, header.start + len(header.tag), tag + button))
        edits.append((header.end, header.end, "</button>"))
    return edits, failures


def named_tag(tag, attr, name):
    value = f'{attr}="{escape(name, quote=True)}"'
    start = re.match(r"<[^\s/>]+", tag).end()
    for match in ATTRIBUTE.finditer(tag, start):
        if match[1].lower() == attr:
            return tag[:match.start()] + value + tag[match.end():]
    return tag[:start] + " " + value + tag[start:]


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--check", action="store_true", help="verify without changing files")
    parser.add_argument("html_dir", type=Path)
    args = parser.parse_args()
    root = args.html_dir.resolve()
    pages = sorted(root.rglob("*.html"))
    if not pages:
        parser.exit(1, f"No generated HTML pages in {root}\n")
    failures = frames = images = changed = disclosures = 0
    for page in pages:
        # Read bytes to preserve original line endings on every platform.
        source = page.read_bytes().decode("utf-8")
        lower = source.lower()
        if "<iframe" not in lower and "<img" not in lower and "dynheader" not in lower:
            continue
        visuals = Visuals(source)
        frames += visuals.frames
        images += visuals.images
        edits = []
        for target in visuals.targets:
            name = ""
            if not args.check:
                try:
                    name = accessible_name(target, page, root, visuals.page_title)
                except (OSError, ElementTree.ParseError) as error:
                    print(f"{page.relative_to(root)}: {error}", file=sys.stderr)
            if not name:
                failures += 1
                if failures <= 20:
                    print(f"{page.relative_to(root)}: missing {target.attr} for {target.source}",
                          file=sys.stderr)
            else:
                edits.append((target.offset, target.offset + len(target.tag), named_tag(target.tag, target.attr, name)))
                if target.panel_id in visuals.call_names:
                    visuals.call_names[target.panel_id] = name
                changed += 1
        panel_edits, invalid_panels = disclosure_edits(visuals, args.check)
        edits.extend(panel_edits)
        disclosures += len(visuals.graph_panels)
        for panel in invalid_panels:
            failures += 1
            if failures <= 20:
                print(f"{page.relative_to(root)}: invalid graph disclosure for {panel}", file=sys.stderr)
        if edits:
            parts = []
            offset = 0
            for start, end, replacement in sorted(edits):
                parts.extend((source[offset:start], replacement))
                offset = end
            parts.append(source[offset:])
            page.write_bytes("".join(parts).encode("utf-8"))
    print(f"{len(pages)} HTML pages, {frames} SVG frames, {images} figure images, "
          f"{changed} names added, {disclosures} graph disclosures, {failures} accessibility errors")
    svg_result = process_svg_keyboard(root, args.check)
    return int(bool(failures or svg_result))


if __name__ == "__main__":
    sys.exit(main())
