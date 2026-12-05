import docs from './generated/docs.json';

export interface Doc { group: 'guides' | 'design'; slug: string; path: string; title: string; html: string }
export const DOCS = docs as Doc[];
export const GROUPS: [Doc['group'], string][] = [['guides', 'Guides and report'], ['design', 'Design documents']];
