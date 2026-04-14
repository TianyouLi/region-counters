#!/usr/bin/env python3
"""
Convert an EDP event file (e.g., icelake_server_events.txt) to an
EMON API XML configuration file.

This lets you reuse existing EDP event definitions with the EMON API
Marker mode for region-level profiling, and the output .dat file
remains compatible with EDP/pyEDP post-processing.

Usage:
    python3 edp_events_to_xml.py <edp_events.txt> [-o config.xml]
                                                   [--duration 0.1]
                                                   [--output-file emon_output.dat]
                                                   [--metrics icelake_server.xml]

Example:
    python3 edp_events_to_xml.py \\
        /opt/intel/oneapi/vtune/2025.4/config/edp/icelake_server_events.txt \\
        -o emon_api_full_config.xml \\
        --output-file emon_output.dat
"""
import argparse
import re
import sys
import xml.etree.ElementTree as ET
from xml.dom import minidom


def parse_edp_events(filepath):
    """Parse an EDP event file and return a list of unique event names."""
    events = []
    seen = set()

    with open(filepath, "r") as f:
        for line in f:
            line = line.strip()

            # Skip comments, empty lines, EMON CLI flags, group separators
            if not line or line.startswith("#") or line.startswith("-") or line == ")":
                continue
            if line == ";":
                continue
            if line == "(":
                continue

            # The event name is the first token (may have modifiers like :SUP)
            event = line.split()[0]

            # Deduplicate: same event may appear in multiple groups
            # Keep the first occurrence (EDP expects all groups' events)
            # For EMON API, list each unique event once
            if event not in seen:
                events.append(event)
                seen.add(event)

    return events


def parse_edp_metrics(filepath):
    """Parse an EDP metric XML file and extract metric definitions.
    Returns a list of (name, events_dict, formula) tuples."""
    metrics = []
    try:
        tree = ET.parse(filepath)
        root = tree.getroot()
        for metric_el in root.iter("metric"):
            name = metric_el.get("name", "")
            events = {}
            formula = ""
            for event_el in metric_el.findall("event"):
                alias = event_el.get("alias", "")
                events[alias] = event_el.text or ""
            for formula_el in metric_el.findall("formula"):
                formula = formula_el.text or ""
            times = {}
            for time_el in metric_el.findall("time"):
                alias = time_el.get("alias", "")
                times[alias] = time_el.text or ""
            constants = {}
            for const_el in metric_el.findall("constant"):
                alias = const_el.get("alias", "")
                constants[alias] = const_el.text or ""
            if name and formula:
                metrics.append({
                    "name": name,
                    "events": events,
                    "times": times,
                    "constants": constants,
                    "formula": formula,
                })
    except Exception as e:
        print(f"Warning: could not parse metrics file: {e}", file=sys.stderr)

    return metrics


def build_xml(events, metrics=None, duration=0.1, output_file="emon_output.dat"):
    """Build the EMON API XML configuration."""
    root = ET.Element("root")
    root.append(ET.Comment(" EMON API Configuration - Generated from EDP event file "))

    # <emon_config> section
    emon_config = ET.SubElement(root, "emon_config")

    for event in events:
        el = ET.SubElement(emon_config, "emon_event")
        el.text = event

    el = ET.SubElement(emon_config, "duration")
    el.text = str(duration)

    el = ET.SubElement(emon_config, "start_paused")
    el.text = "0"

    el = ET.SubElement(emon_config, "output_file")
    el.text = output_file

    el = ET.SubElement(emon_config, "print_system_time")
    el.text = "1"

    el = ET.SubElement(emon_config, "additional_options")
    el.text = "-experimental"

    # <metric> sections
    # Always include basic metrics
    basic_metrics = [
        {
            "name": "CPI",
            "events": {"a": "CPU_CLK_UNHALTED.THREAD", "b": "INST_RETIRED.ANY"},
            "formula": "a/b",
        },
        {
            "name": "IPC",
            "events": {"a": "INST_RETIRED.ANY", "b": "CPU_CLK_UNHALTED.THREAD"},
            "formula": "a/b",
        },
        {
            "name": "CPU_UTILIZATION",
            "events": {"a": "CPU_CLK_UNHALTED.REF_TSC"},
            "times": {"t": "TIME_STAMP_IN_CYCLES"},
            "formula": "100*a/t",
        },
    ]

    for m in basic_metrics:
        metric_el = ET.SubElement(root, "metric", name=m["name"])
        for alias, evt in m["events"].items():
            ev = ET.SubElement(metric_el, "event", alias=alias)
            ev.text = evt
        for alias, t in m.get("times", {}).items():
            tv = ET.SubElement(metric_el, "time", alias=alias)
            tv.text = t
        for alias, c in m.get("constants", {}).items():
            cv = ET.SubElement(metric_el, "constant", alias=alias)
            cv.text = c
        f = ET.SubElement(metric_el, "formula")
        f.text = m["formula"]

    # Add metrics from EDP metric XML if provided
    if metrics:
        for m in metrics:
            metric_el = ET.SubElement(root, "metric", name=m["name"])
            for alias, evt in m["events"].items():
                ev = ET.SubElement(metric_el, "event", alias=alias)
                ev.text = evt
            for alias, t in m.get("times", {}).items():
                tv = ET.SubElement(metric_el, "time", alias=alias)
                tv.text = t
            for alias, c in m.get("constants", {}).items():
                cv = ET.SubElement(metric_el, "constant", alias=alias)
                cv.text = c
            f = ET.SubElement(metric_el, "formula")
            f.text = m["formula"]

    # Pretty-print
    xml_str = ET.tostring(root, encoding="unicode")
    dom = minidom.parseString(xml_str)
    return dom.toprettyxml(indent="    ", encoding=None)


def main():
    parser = argparse.ArgumentParser(
        description="Convert EDP event file to EMON API XML config"
    )
    parser.add_argument("edp_events", help="Path to EDP event file (.txt)")
    parser.add_argument("-o", "--output", default="emon_api_config_full.xml",
                        help="Output XML config file (default: emon_api_config_full.xml)")
    parser.add_argument("--duration", type=float, default=0.1,
                        help="Sampling duration in seconds (default: 0.1)")
    parser.add_argument("--output-file", default="emon_output.dat",
                        help="EMON data output file (default: emon_output.dat)")
    parser.add_argument("--metrics",
                        help="Optional EDP metric XML file to include metrics")

    args = parser.parse_args()

    events = parse_edp_events(args.edp_events)
    print(f"Parsed {len(events)} unique events from {args.edp_events}")

    metrics = None
    if args.metrics:
        metrics = parse_edp_metrics(args.metrics)
        print(f"Parsed {len(metrics)} metrics from {args.metrics}")

    xml_content = build_xml(
        events,
        metrics=metrics,
        duration=args.duration,
        output_file=args.output_file,
    )

    with open(args.output, "w") as f:
        f.write(xml_content)

    print(f"Written to {args.output}")
    print(f"\nUsage with EMON API:")
    print(f'  EMONConfig("{args.output}");')
    print(f"\nUsage with emon CLI (for verification):")
    print(f"  emon -i {args.edp_events} -f {args.output_file} -- ./your_workload")


if __name__ == "__main__":
    main()
