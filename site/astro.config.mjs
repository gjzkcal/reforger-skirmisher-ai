import { defineConfig } from 'astro/config';
import starlight from '@astrojs/starlight';

export default defineConfig({
  site: 'https://gjzkcal.github.io',
  // GitHub Pages は、リポジトリの名前の下で公開する。ページの中のリンクは、これに左右されないよう、相対パスで書く
  base: '/reforger-skirmisher-ai',
  trailingSlash: 'always',
  integrations: [
    starlight({
      title: 'Skirmisher AI',
      description: 'An AI behaviour mod for Arma Reforger.',
      defaultLocale: 'root',
      locales: {
        root: { label: 'English', lang: 'en' },
        ja: { label: '日本語', lang: 'ja' },
      },
      social: [
        { icon: 'github', label: 'GitHub', href: 'https://github.com/gjzkcal/reforger-skirmisher-ai' },
      ],
      customCss: ['./src/styles/theme.css'],
      sidebar: [
        { label: 'Overview', translations: { ja: 'はじめに' }, link: '/' },
        { slug: 'features' },
        { slug: 'setup' },
        { slug: 'help' },
      ],
    }),
  ],
});
