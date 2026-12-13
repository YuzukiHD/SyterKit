import { visit } from 'unist-util-visit';

/**
 * Prefix root-absolute links with Astro's `base` path.
 *
 * Astro leaves links written in Markdown/MDX untouched, so a site deployed
 * under a subpath (for example `/SyterKit` on GitHub Pages) would otherwise
 * point at the domain root. Relative and external links are left alone.
 */
export default function remarkBaseLinks(base = '/') {
  const prefix = base === '/' ? '' : base.replace(/\/$/, '');

  const rewrite = (url) => {
    if (!prefix || !url || !url.startsWith('/') || url.startsWith('//')) {
      return url;
    }
    if (url === prefix || url.startsWith(`${prefix}/`)) {
      return url;
    }
    return `${prefix}${url}`;
  };

  return (tree) => {
    visit(tree, ['link', 'image', 'definition'], (node) => {
      node.url = rewrite(node.url);
    });
  };
}
