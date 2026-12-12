/* The app bridge: query parameters, theme switching, RTL chrome and reading
   progress. Inlined before the React bundle, so it also runs when the site is
   opened directly from the file system. */
(function () {
  'use strict';

  var params = new URLSearchParams(window.location.search);
  var initialTheme = params.get('theme');
  var initialLang = (params.get('lang') || 'en').toLowerCase();
  var embedded = params.get('embed') === '1';

  window.__infinitEmbedded = embedded;

  window.__infinitSetTheme = function (theme) {
    var value = theme === 'dark' ? 'dark' : 'light';
    document.documentElement.setAttribute('data-theme', value);
    try {
      localStorage.setItem('infinit-study-theme', value);
    } catch (error) {
      /* file storage can be unavailable */
    }
    try {
      window.dispatchEvent(new CustomEvent('infinit:theme', { detail: value }));
    } catch (error) {
      /* older WebViews may not support CustomEvent */
    }
  };

  if (initialTheme === 'dark' || initialTheme === 'light') {
    window.__infinitSetTheme(initialTheme);
  } else {
    var storedTheme = null;
    try {
      storedTheme = localStorage.getItem('infinit-study-theme');
    } catch (error) {
      /* ignore */
    }
    if (storedTheme !== 'light' && storedTheme !== 'dark') {
      storedTheme = window.matchMedia && window.matchMedia('(prefers-color-scheme: dark)').matches
        ? 'dark'
        : 'light';
    }
    document.documentElement.setAttribute('data-theme', storedTheme);
  }

  document.documentElement.setAttribute('lang', initialLang === 'fa' ? 'fa' : 'en');
  document.documentElement.setAttribute('dir', initialLang === 'fa' ? 'rtl' : 'ltr');

  function readReadSet() {
    try {
      return new Set(JSON.parse(localStorage.getItem('infinit.study.read') || '[]'));
    } catch (error) {
      return new Set();
    }
  }

  function hashForArticle(id) {
    return id ? '#/article/' + id : '';
  }

  window.__infinitStudy = {
    embedded: embedded,
    isRtl: initialLang === 'fa',
    markRead: function (id) {
      var hash = hashForArticle(id);
      if (!hash) return;
      var read = readReadSet();
      read.add(hash);
      try {
        localStorage.setItem('infinit.study.read', JSON.stringify(Array.from(read)));
        localStorage.setItem('infinit.study.lastArticle', hash);
      } catch (error) {
        /* ignore */
      }
    },
    readArticles: function () {
      return readReadSet();
    },
    lastArticle: function () {
      try {
        return localStorage.getItem('infinit.study.lastArticle') || '';
      } catch (error) {
        return '';
      }
    },
    readScroll: function (id) {
      if (!id) return 0;
      try {
        var value = Number(localStorage.getItem('infinit.study.scroll:' + hashForArticle(id)) || '0');
        return Number.isFinite(value) && value > 0 ? value : 0;
      } catch (error) {
        return 0;
      }
    },
    saveScroll: function (id, offset) {
      if (!id) return;
      try {
        localStorage.setItem('infinit.study.scroll:' + hashForArticle(id), String(offset));
      } catch (error) {
        /* ignore */
      }
    },
  };

  function updateLanguageChrome() {
    var banner = document.getElementById('lang-banner');
    if (!banner) return;
    var rtl = document.documentElement.getAttribute('dir') === 'rtl';
    banner.hidden = !rtl;
    banner.textContent = rtl
      ? 'نسخهٔ انگلیسی کتابخانه — متن مقاله‌ها به انگلیسی است.'
      : '';
  }

  if (document.readyState === 'loading') {
    document.addEventListener('DOMContentLoaded', updateLanguageChrome);
  } else {
    updateLanguageChrome();
  }
})();
