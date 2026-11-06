(function () {
  'use strict';

  const SCHEMA_VERSION = 2;
  const tr = value => window.MOT_I18N?.translate?.(value) || value;

  function create(options) {
    const portal = options.portal;
    const page = String(options.page || 'dashboard');
    const breakpoint = Number(options.breakpoint || 900);
    const definitions = (options.containers || []).map(definition => ({
      ...definition,
      element: document.querySelector(definition.selector)
    })).filter(definition => definition.element);
    let mode = matchMedia(`(max-width:${breakpoint}px)`).matches ? 'mobile' : 'desktop';
    let editing = false;
    let sortables = [];
    let snapshot = null;

    definitions.forEach(definition => {
      definition.items = [...definition.element.querySelectorAll(':scope > [data-layout-id]')];
      definition.defaults = {
        desktop: defaultOrder(definition.items, 'desktop'),
        mobile: defaultOrder(definition.items, 'mobile')
      };
      definition.items.forEach(item => addHandle(item));
    });

    const toolbar = buildToolbar(options.toolbarParent, options.toolbarAfter);
    toolbar.dataset.layoutPage = page;
    const editButton = toolbar.querySelector('[data-layout-action="edit"]');
    const saveButton = toolbar.querySelector('[data-layout-action="save"]');
    const cancelButton = toolbar.querySelector('[data-layout-action="cancel"]');
    const resetButton = toolbar.querySelector('[data-layout-action="reset"]');

    function defaultOrder(items, targetMode) {
      return [...items].sort((left, right) => {
        const leftOrder = Number(left.dataset[targetMode === 'mobile' ? 'layoutDefaultMobile' : 'layoutDefaultDesktop']);
        const rightOrder = Number(right.dataset[targetMode === 'mobile' ? 'layoutDefaultMobile' : 'layoutDefaultDesktop']);
        return (Number.isFinite(leftOrder) ? leftOrder : items.indexOf(left))
          - (Number.isFinite(rightOrder) ? rightOrder : items.indexOf(right));
      }).map(item => item.dataset.layoutId);
    }

    function storageName(targetMode = mode) {
      return `layout.${page}.${targetMode}.v${SCHEMA_VERSION}`;
    }

    function readOrders(targetMode = mode) {
      try {
        const value = JSON.parse(portal.readPreference(storageName(targetMode)) || '{}');
        return value && typeof value === 'object' ? value : {};
      } catch (_error) {
        return {};
      }
    }

    function currentOrders() {
      return Object.fromEntries(definitions.map(definition => [
        definition.id,
        [...definition.element.querySelectorAll(':scope > [data-layout-id]')].map(item => item.dataset.layoutId)
      ]));
    }

    function applyOrders(orders, useDefaults = false) {
      definitions.forEach(definition => {
        const preferred = useDefaults ? definition.defaults[mode] : orders?.[definition.id];
        const known = new Map(definition.items.map(item => [item.dataset.layoutId, item]));
        const order = [...(Array.isArray(preferred) ? preferred : definition.defaults[mode])];
        definition.items.forEach(item => { if (!order.includes(item.dataset.layoutId)) order.push(item.dataset.layoutId); });
        order.forEach((id, index) => {
          const item = known.get(id);
          if (!item) return;
          definition.element.appendChild(item);
          item.style.order = String(orderValue(definition, index));
        });
      });
      window.dispatchEvent(new Event('resize'));
    }

    function setEditing(next) {
      editing = Boolean(next);
      document.documentElement.classList.toggle('layout-editing', editing);
      toolbar.dataset.editing = String(editing);
      editButton.hidden = editing;
      saveButton.hidden = !editing;
      cancelButton.hidden = !editing;
      resetButton.hidden = !editing;
      destroySortables();
      if (!editing) return;
      snapshot = currentOrders();
      if (!window.Sortable) return;
      sortables = definitions.map(definition => new window.Sortable(definition.element, {
        animation: 160,
        draggable: '[data-layout-id]',
        handle: '.layout-drag-handle',
        ghostClass: 'layout-ghost',
        chosenClass: 'layout-chosen',
        forceFallback: true,
        fallbackTolerance: 4,
        onEnd: event => {
          const definition = definitions.find(candidate => candidate.element === event.to);
          [...event.to.querySelectorAll(':scope > [data-layout-id]')]
            .forEach((item, index) => { item.style.order = String(orderValue(definition, index)); });
          window.dispatchEvent(new Event('resize'));
        }
      }));
    }

    function destroySortables() {
      sortables.forEach(sortable => sortable.destroy());
      sortables = [];
    }

    function orderValue(definition, index) {
      const configuredBase = definition?.orderBase?.[mode] ?? definition?.orderBase ?? 0;
      const base = Number(configuredBase);
      return (Number.isFinite(base) ? base : 0) + index + 1;
    }

    function save() {
      portal.writePreference(storageName(), JSON.stringify(currentOrders()));
      snapshot = null;
      setEditing(false);
    }

    function cancel() {
      if (snapshot) applyOrders(snapshot);
      snapshot = null;
      setEditing(false);
    }

    function reset() {
      applyOrders({}, true);
    }

    function addHandle(item) {
      if (item.querySelector(':scope > .layout-drag-handle')) return;
      const handle = document.createElement('button');
      handle.type = 'button';
      handle.className = 'layout-drag-handle';
      handle.textContent = '↕';
      handle.setAttribute('aria-label', tr('Bereich verschieben'));
      handle.setAttribute('title', tr('Bereich verschieben'));
      handle.addEventListener('keydown', event => {
        if (!editing || !['ArrowUp', 'ArrowLeft', 'ArrowDown', 'ArrowRight'].includes(event.key)) return;
        event.preventDefault();
        const previous = ['ArrowUp', 'ArrowLeft'].includes(event.key);
        const sibling = previous ? item.previousElementSibling : item.nextElementSibling;
        if (!sibling?.matches?.('[data-layout-id]')) return;
        if (previous) sibling.before(item); else sibling.after(item);
        const definition = definitions.find(candidate => candidate.element === item.parentElement);
        [...item.parentElement.querySelectorAll(':scope > [data-layout-id]')]
          .forEach((child, index) => { child.style.order = String(orderValue(definition, index)); });
        handle.focus();
        window.dispatchEvent(new Event('resize'));
      });
      item.prepend(handle);
    }

    function buildToolbar(parentSelector, afterSelector) {
      const bar = document.createElement('div');
      bar.className = 'layout-toolbar';
      bar.setAttribute('aria-label', tr('Dashboard-Anordnung'));
      bar.innerHTML = `
        <button type="button" data-layout-action="edit">${tr('Anordnung bearbeiten')}</button>
        <button type="button" data-layout-action="save" hidden>${tr('Anordnung speichern')}</button>
        <button type="button" data-layout-action="cancel" hidden>${tr('Abbrechen')}</button>
        <button type="button" data-layout-action="reset" hidden>${tr('Standard wiederherstellen')}</button>`;
      const parent = document.querySelector(parentSelector);
      const anchor = document.querySelector(afterSelector);
      if (parent) parent.appendChild(bar);
      else if (anchor) anchor.insertAdjacentElement('afterend', bar);
      return bar;
    }

    editButton.addEventListener('click', () => setEditing(true));
    saveButton.addEventListener('click', save);
    cancelButton.addEventListener('click', cancel);
    resetButton.addEventListener('click', reset);
    applyOrders(readOrders());

    const media = matchMedia(`(max-width:${breakpoint}px)`);
    media.addEventListener?.('change', event => {
      if (editing) cancel();
      mode = event.matches ? 'mobile' : 'desktop';
      applyOrders(readOrders());
    });

    return Object.freeze({ save, cancel, reset, destroy: destroySortables });
  }

  window.MOTDashboardLayout = Object.freeze({ create });
})();
