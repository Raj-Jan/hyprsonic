import re
import os
import sys
import xml.etree.ElementTree as ET

# Regex to split commands and numbers
COMMAND_RE = re.compile(r"""
    ([MmZzLlHhVvCcSsQqTtAa])     # SVG command letters
    |                           # OR
    ([+-]?                      # optional sign
     (?:\d+\.\d*|\.\d+|\d+)     # int or float
     (?:[eE][+-]?\d+)?          # optional scientific notation
    )
""", re.VERBOSE)

def parse_cmd(cmd, tokens, i, x, y):

	if cmd == 'M':
		x = float(tokens[i + 0])
		y = float(tokens[i + 1])
		print(f"\tcairo_move_to(cr, {x}, {y});")
		return i + 2, x, y

	if cmd == 'L':
		x = float(tokens[i + 0])
		y = float(tokens[i + 1])
		print(f"\tcairo_line_to(cr, {x}, {y});")
		return i + 2, x, y

	if cmd == 'H':
		x = float(tokens[i + 0])
		print(f"\tcairo_line_to(cr, {x}, {y});")
		return i + 1, x, y

	if cmd == 'V':
		y = float(tokens[i + 0])
		print(f"\tcairo_line_to(cr, {x}, {y});")
		return i + 1, x, y

	if cmd == 'C':
		x1 = float(tokens[i + 0])
		y1 = float(tokens[i + 1])
		x2 = float(tokens[i + 2])
		y2 = float(tokens[i + 3])
		x = float(tokens[i + 4])
		y = float(tokens[i + 5])
		print(f"\tcairo_curve_to(cr, {x1}, {y1}, {x2}, {y2}, {x}, {y});")
		return i + 6, x, y

	if cmd == 'Z':
		print("\tcairo_close_path(cr);")
		return i + 0, x, y

	return -1, x, y


def extract_paths(svg_file):
    tree = ET.parse(svg_file)
    root = tree.getroot()

    ns = {'svg': 'http://www.w3.org/2000/svg'}
    paths = []

    for elem in root.findall('.//svg:path', ns):
        d = elem.get('d')
        if d:
            paths.append(d)

    return paths


if __name__ == "__main__":

	if len(sys.argv) < 2:
		print("Usage: python svg2cairo.py input.svg")
		sys.exit(1)

	svg_file = sys.argv[1]
	paths = extract_paths(svg_file)
	name = os.path.splitext(os.path.basename(svg_file))[0]
	n = 0

	for d in paths:
		tokens = []

		for match in COMMAND_RE.finditer(d):
			cmd, num = match.groups()
			tokens.append(cmd if cmd is not None else num)

		n = n + 1
		i = 0
		x = 0.0
		y = 0.0
		last_cmd = tokens[0]

		print(f"void cairo_svg_{name}_{n}(cairo_t* cr)")
		print("{")
		print("\tcairo_new_path(cr);")

		while i < len(tokens):
			cmd = tokens[i]

			_i, x, y = parse_cmd(cmd, tokens, i + 1, x, y)

			if _i >= 0:
				last_cmd = cmd
				i = _i
				continue
			
			i, x, y = parse_cmd(last_cmd, tokens, i, x, y)

		print("}")
