type Attribute = string | number | boolean | null | undefined | EventListener;
type Child = Node | string | number | null | undefined;

export function element<K extends keyof HTMLElementTagNameMap>(
  tag: K,
  properties: Record<string, Attribute> = {},
  ...children: (Child | Child[])[]
): HTMLElementTagNameMap[K] {
  const node = document.createElement(tag);
  for (const [key, value] of Object.entries(properties)) {
    if (key.startsWith("on") && typeof value === "function")
      node.addEventListener(key.slice(2), value);
    else if (value === true) node.setAttribute(key, "");
    else if (value !== false && value != null) node.setAttribute(key, String(value));
  }
  node.append(...children.flat().filter((child) => child != null).map((child) =>
    typeof child === "number" ? String(child) : child,
  ));
  return node;
}

export function titleCase(text: string) {
  if (text === "ibm" || text === "gnu") return text.toUpperCase();
  return text[0].toUpperCase() + text.slice(1);
}
