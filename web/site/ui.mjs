export function element(tag, properties = {}, ...children) {
  const node = document.createElement(tag);
  for (const [key, value] of Object.entries(properties)) {
    if (key.startsWith("on")) node.addEventListener(key.slice(2), value);
    else if (value === true) node.setAttribute(key, "");
    else if (value !== false && value != null) node.setAttribute(key, value);
  }
  node.append(...children.flat().filter((child) => child != null));
  return node;
}

export function button(label, click, attributes = {}) {
  return element(
    "button",
    { type: "button", onclick: click, ...attributes },
    label,
  );
}

export function field(label, control) {
  return element("label", {}, element("span", {}, label), control);
}

export function select(name, options, initial) {
  return element(
    "select",
    { name },
    options.map(([key, label]) =>
      element("option", { value: key, selected: key === initial }, label),
    ),
  );
}

export function panel(title, ...content) {
  return element(
    "section",
    { class: "panel" },
    element("h2", {}, title),
    ...content,
  );
}

export function titleCase(text) {
  if (text === "ibm" || text === "gnu") return text.toUpperCase();
  return text[0].toUpperCase() + text.slice(1);
}
