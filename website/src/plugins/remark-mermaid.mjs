import { visit } from 'unist-util-visit';

function escapeHtml(str) {
  return str
    .replace(/&/g, '&amp;')
    .replace(/</g, '&lt;')
    .replace(/>/g, '&gt;');
}

export default function remarkMermaid() {
  return (tree) => {
    visit(tree, 'code', (node, index, parent) => {
      if (node.lang !== 'mermaid' || !parent || typeof index !== 'number') {
        return;
      }
      parent.children[index] = {
        type: 'html',
        value: `<div class="mermaid-container"><pre class="mermaid" data-mermaid-source="${encodeURIComponent(node.value)}">${escapeHtml(node.value)}</pre></div>`,
      };
    });
  };
}
