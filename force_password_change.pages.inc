<?php

/**
 * Settings form callback (via backdrop_get_form()).
 */
/**
 * Settings form callback (Backdrop).
 */
/**
 * Settings form callback (Backdrop).
 */
function force_password_change_settings($form, &$form_state) {
  $config = config('force_password_change.settings');

  // Attach CSS.
  $form['#attached']['css'] = array(
    backdrop_get_path('module', 'force_password_change') . '/css/force_password_change_settings.css',
  );

  // First-time login requirement.
  $form['first_time_login_password_change'] = array(
    '#type' => 'checkbox',
    '#title' => t('Force password change on first-time login'),
    '#default_value' => $config->get('force_password_change_first_time_login_password_change', 0),
  );

  // When to check (login vs every page).
  $form['login_or_init'] = array(
    '#type' => 'radios',
    '#title' => t('Check for pending password change'),
    '#options' => array(0 => t('on every page load'), 1 => t('on login only')),
    '#default_value' => $config->get('force_password_change_login_or_init', 0),
    '#description' => t('Select when to check if a user has a pending password change. Checking on every page load adds a little overhead to every page load, but is the most secure method. Checking on login will only check if a change is pending when the user first logs in, but on sites where users may stay logged in for lengthy periods of time, it may be a long time before they are forced to change their password.'),
  );

  // ---- Roles (Backdrop: name => label). Skip anonymous.
  $roles = array();
  $stats = array();
  foreach (user_roles() as $role_name => $label) {
    if ($role_name === 'anonymous') {
      continue;
    }

    if ($role_name === 'authenticated') {
      $user_count    = (int) db_query('SELECT COUNT(uid) FROM {users} WHERE uid > 0')->fetchField();
      $pending_count = (int) db_query('SELECT COUNT(uid) FROM {users} WHERE force_password_change = 1 AND uid > 0')->fetchField();
    }
    else {
      $user_count = (int) db_query('SELECT COUNT(uid) FROM {users_roles} WHERE role = :role', array(':role' => $role_name))->fetchField();
      $pending_count = (int) db_query(
        'SELECT COUNT(u.uid)
           FROM {users} u
           JOIN {users_roles} ur ON ur.uid = u.uid
          WHERE u.force_password_change = 1
            AND u.uid > 0
            AND ur.role = :role',
        array(':role' => $role_name)
      )->fetchField();
    }

    $roles[$role_name] = $label;
    $stats[$role_name] = array('user_count' => $user_count, 'pending_count' => $pending_count);
  }

  // Trigger checkboxes (by role NAME).
  $form['roles'] = array(
    '#type' => 'checkboxes',
    '#options' => $roles,
    '#title' => t('Force users in the following roles to change their password'),
    '#description' => t('Users will be forced to change their password either on their next page load, or on their next login, depending on the setting in "Check for pending password change". If pending password changes are checked on every page load, logged in users will be forced to immediately change their password, and after changing it will be redirected back to the page they were attempting to access.')
      . '<br />' . t('Note: When you return to this page, no roles will be selected. This is because this setting is a trigger, not a persistant state.'),
  );

  // ---- Expiry (rows are keyed by role NAME in Backdrop).
  $expiry_rows = db_query('SELECT role, expiry, weight FROM {force_password_change_expiry} ORDER BY weight ASC, role ASC');
  $expiry = array();
  foreach ($expiry_rows as $row) {
    $expiry[$row->role] = array('expiry' => (int) $row->expiry, 'weight' => $row->weight);
  }

  $form['expiry_data'] = array('#type' => 'value', '#value' => $expiry);

  $form['expiry'] = array(
    '#type' => 'fieldset',
    '#title' => t('Password Expiry'),
    '#collapsible' => TRUE,
  );

  // Enable/disable expiry.
  $form['expiry']['expire_password'] = array(
    '#type' => 'checkbox',
    '#title' => t('Enable password expiration'),
    '#default_value' => $config->get('force_password_change_expire_password', FALSE),
    '#description' => t('When this box is checked, passwords will be set to expire according to the rules set out below. If this box is un-checked, password expiry will be disabled, and the password expiry options below will be ignored.'),
  );

  $form['expiry']['header'] = array(
    '#markup' => '<p>' . t('Select the amount of time after which you would like users in a role to be automatically forced to change their password. Any users who do not change their password in this amount of time will be forced to change their password on their next login or page load (depending on the setting in "Check for pending password change"). If you do not wish passwords to expire for a certain role, leave/set the value for that role to zero.') . '</p>',
  );

  $form['expiry']['table'] = array('#tree' => TRUE, '#theme' => 'force_password_change_expiry');

  $time_period = array('hours', 'days', 'weeks', 'years');
  $heaviest_weight = 0;

  // Existing rows.
  foreach ($expiry as $role_name => $data) {
    $form['expiry']['table'][$role_name]['role'] = array('#markup' => $roles[$role_name]);

    $expires = isset($data['expiry']) ? (int) $data['expiry'] : 0;
    if ($expires === 0) {
      $time_period_default   = 0; // hours
      $time_quantity_default = 0;
    }
    else {
      $year = 60 * 60 * 24 * 365;
      if ($expires % $year === 0) {
        $time_period_default   = 3; $time_quantity_default = $expires / $year;
      }
      else {
        $week = 60 * 60 * 24 * 7;
        if ($expires % $week === 0) {
          $time_period_default = 2; $time_quantity_default = $expires / $week;
        }
        else {
          $day = 60 * 60 * 24;
          if ($expires % $day === 0) {
            $time_period_default = 1; $time_quantity_default = $expires / $day;
          }
          else {
            $hour = 60 * 60;
            $time_period_default = 0; $time_quantity_default = ($expires % $hour === 0) ? $expires / $hour : 0;
          }
        }
      }
    }

    // Use number element so "0" ALWAYS renders.
    $form['expiry']['table'][$role_name]['time_quantity'] = array(
      '#type' => 'number',
      '#default_value' => (int) $time_quantity_default, // 0 shows as 0
      '#min' => 0,
      '#step' => 1,
      '#size' => 4,
    );
    $form['expiry']['table'][$role_name]['time_period'] = array(
      '#type' => 'select',
      '#options' => $time_period,
      '#default_value' => $time_period_default,
    );
    $form['expiry']['table'][$role_name]['weight'] = array(
      '#type' => 'weight',
      '#delta' => count($roles),
      '#default_value' => ($data['weight'] !== '') ? $data['weight'] : 0,
    );

    $heaviest_weight = ($data['weight'] !== '') ? $data['weight'] : 0;
  }

  // New roles (no saved row): default to "0 hours".
  foreach ($roles as $role_name => $label) {
    if (!isset($form['expiry']['table'][$role_name])) {
      $heaviest_weight++;
      $form['expiry']['table'][$role_name]['role'] = array('#markup' => $label);
      $form['expiry']['table'][$role_name]['time_quantity'] = array(
        '#type' => 'number',
        '#default_value' => 0,
        '#min' => 0,
        '#step' => 1,
        '#size' => 4,
      );
      $form['expiry']['table'][$role_name]['time_period'] = array(
        '#type' => 'select',
        '#options' => $time_period,
        '#default_value' => 0, // hours
      );
      $form['expiry']['table'][$role_name]['weight'] = array(
        '#type' => 'weight',
        '#delta' => count($roles),
        '#default_value' => $heaviest_weight,
      );
    }
  }

  $form['expiry']['footer'] = array(
    '#markup' => '<p>' . t('Drag and drop the rows to set the priority for password expiry. The roles with the highest priority should be placed at the top of the list. If a user is a member of more than one role, then the time after which their password expires will be determined by whichever of their roles has the highest priority (highest in the list). Expiry rules for any roles of lower priority (lower in the list) will be ignored. As such, any roles lower in priority (below) the authenticated user role will effectively be ignored, since all users are members of the authenticated users role.') . '</p>',
  );

  // Stats (used by theme function).
  $form['stats'] = array('#type' => 'value', '#value' => $stats);

  // Change password URL.
  $form['change_password_url'] = array(
    '#type' => 'textfield',
    '#title' => t('Path to password change URL'),
    '#description' => t('Only change this URL you have implemented a module that changes the user password URL from user/[UID]/edit to something else. Use !uid in place of the user id')
      . '<br />' . t('WARNING: if you set this URL to an invalid URL, you could break your site, so backup your files first, and double check the path before setting it.'),
    '#default_value' => $config->get('force_password_change_change_password_url', 'user/!uid/edit'),
  );

  $form['submit'] = array('#type' => 'submit', '#value' => t('Submit'));
  return $form;
}

/**
 * Submit handler for the settings form.
 */
function force_password_change_settings_submit($form, &$form_state) {
  $selected_roles = array();

  // Persist using prefixed keys to match your config file.
  config_set('force_password_change.settings', 'force_password_change_change_password_url', $form_state['values']['change_password_url']);
  config_set('force_password_change.settings', 'force_password_change_first_time_login_password_change', $form_state['values']['first_time_login_password_change']);
  config_set('force_password_change.settings', 'force_password_change_login_or_init', $form_state['values']['login_or_init']);
  config_set('force_password_change.settings', 'force_password_change_expire_password', $form_state['values']['expire_password']);


  $au = FALSE;

  foreach ($form_state['values']['roles'] as $role_name) {
    if (empty($role_name)) {
      continue;
    }

    if ($role_name === 'authenticated') {
      // All users.
      force_password_change_force_users();
      $selected_roles[] = $role_name;
      $au = TRUE;
    }
    else {
      $selected_roles[] = $role_name;

      if (!$au) {
        $uids = db_query('SELECT uid FROM {users_roles} WHERE role = :role', array(':role' => $role_name))->fetchCol();
        if (!empty($uids)) {
          force_password_change_force_users($uids);
        }
      }
    }
  }

  if (!empty($selected_roles)) {
    db_update('force_password_change_roles')
      ->fields(array('last_force' => REQUEST_TIME))
      ->condition('role', $selected_roles, 'IN')
      ->execute();

    $roles = user_roles();
    $list = '<ul>';
    foreach ($selected_roles as $rn) {
      $list .= '<li>' . check_plain($roles[$rn]) . '</li>';
    }
    $list .= '</ul>';

    if ($form_state['values']['login_or_init']) {
      backdrop_set_message(t('Users in the following roles will be required to change their password on their next login: !list', array('!list' => $list)), 'status');
    }
    else {
      backdrop_set_message(t('Users in the following roles will be required to immediately change their password: !list', array('!list' => $list)), 'status');
    }
  }

  // Store both config keys for compatibility.
  config_set('force_password_change.settings', 'expire_password', $form_state['values']['expire_password']);
  config_set('force_password_change.settings', 'force_password_change_expire_password', $form_state['values']['expire_password']);

  // Prepare insert for new roles in expiry table (role name).
  $query = db_insert('force_password_change_expiry')->fields(array('role', 'expiry', 'weight'));
  $execute_query = FALSE;

  foreach ($form_state['values']['table'] as $role_name => $expiry) {
    $multiplier = array(60 * 60, 60 * 60 * 24, 60 * 60 * 24 * 7, 60 * 60 * 24 * 365);
    $time_period = (int) $expiry['time_quantity'] * (int) $multiplier[(int) $expiry['time_period']];

    if (isset($form_state['values']['expiry_data'][$role_name])
      && ($time_period != $form_state['values']['expiry_data'][$role_name]['expiry']
        || $expiry['weight'] != $form_state['values']['expiry_data'][$role_name]['weight'])) {
      db_update('force_password_change_expiry')
        ->fields(array('expiry' => $time_period, 'weight' => (int) $expiry['weight']))
        ->condition('role', $role_name)
        ->execute();
    }
    elseif (!isset($form_state['values']['expiry_data'][$role_name])) {
      $query->values(array('role' => $role_name, 'expiry' => $time_period, 'weight' => (int) $expiry['weight']));
      $execute_query = TRUE;
    }
  }

  if ($execute_query) {
    $query->execute();
  }
}

/**
 * Details page for a particular role (role NAME).
 */
function force_password_change_list($role_name) {
  $config = config('force_password_change.settings');
  $roles = user_roles();

  if ($role_name === 'anonymous' || !isset($roles[$role_name])) {
    backdrop_set_title(t("Error: role doesn't exist"));
    return t("Error: role doesn't exist.");
  }

  backdrop_set_title(t('Force Password Change details for !role', array('!role' => $roles[$role_name])));

  // Last force timestamp for this role.
  $ts = db_query('SELECT last_force FROM {force_password_change_roles} WHERE role = :role', array(':role' => $role_name))->fetchField();
  $variables['last_change'] = ($ts) ? format_date($ts, 'small') : t('Never');

  // Pending users.
  $pending_query = db_select('users', 'u')->extend('PagerDefault')->extend('TableSort')->element(0);
  $alias = $pending_query->join('force_password_change_users', 'fpcu', 'fpcu.uid = u.uid');
  $pending_query
    ->addTag('force_password_change_pending_users')
    ->fields('u', array('uid', 'name', 'created'))
    ->fields($alias, array('last_force', 'last_password_change'))
    ->limit(100)
    ->condition('u.force_password_change', 1);

  if ($role_name !== 'authenticated') {
    $alias2 = $pending_query->join('users_roles', 'ur', 'ur.uid = u.uid');
    $pending_query->condition($alias2 . '.role', $role_name);
  }

  $pending_header = array(
    array('data' => t('Username'), 'field' => 'u.name', 'sort' => 'asc'),
    array('data' => t('Last Forced Password Change'), 'field' => $alias . '.last_force'),
    array('data' => t('Last Password Change'), 'field' => $alias . '.last_password_change'),
  );
  $pending_query->orderByHeader($pending_header);
  $pending_user_data = $pending_query->execute();

  $rows = array();
  $force_password_change_installation_date = $config->get('installation_date', 0);
  $forced_uids = $config->get('first_time_uids', array());

  foreach ($pending_user_data as $pending_user) {
    $row = array();
    $row[] = (user_access('access user profiles')) ? l($pending_user->name, 'user/' . $pending_user->uid) : $pending_user->name;

    if ($pending_user->last_force != '') {
      $last_force = format_date($pending_user->last_force, 'small');
    }
    elseif ($config->get('first_login_change', FALSE) && $pending_user->created > $force_password_change_installation_date) {
      $last_force = t('Their first login');
    }
    else {
      if (!empty($forced_uids) && isset($forced_uids[$pending_user->uid])) {
        $last_force = t('Their first login');
      }
      elseif ($pending_user->last_password_change != '') {
        $last_force = t('Their first login');
      }
      else {
        $last_force = t('Never');
      }
    }

    $row[] = $last_force;
    $row[] = ($pending_user->last_password_change != '') ? format_date($pending_user->last_password_change, 'small') : t('Never');
    $rows[] = $row;
  }

  if (!count($rows)) {
    $rows[] = array(array('data' => t('No users found'), 'colspan' => 3));
  }

  $variables['pending_users_table'] = theme('table', array('header' => $pending_header, 'rows' => $rows)) . theme('pager');

  // Non-pending users.
  $nonpending_query = db_select('users', 'u')->extend('PagerDefault')->extend('TableSort')->element(1);
  $alias = $nonpending_query->join('force_password_change_users', 'fpcu', 'fpcu.uid = u.uid');
  $nonpending_query
    ->addTag('force_password_change_nonpending_users')
    ->fields('u', array('uid', 'name', 'created'))
    ->fields($alias, array('last_force', 'last_password_change'))
    ->limit(100)
    ->condition('u.force_password_change', 0);

  if ($role_name !== 'authenticated') {
    $alias2 = $nonpending_query->join('users_roles', 'ur', 'ur.uid = u.uid');
    $nonpending_query->condition($alias2 . '.role', $role_name);
  }

  $nonpending_header = array(
    array('data' => t('Username'), 'field' => 'u.name', 'sort' => 'asc'),
    array('data' => t('Last Forced Password Change'), 'field' => $alias . '.last_force'),
    array('data' => t('Last Password Change'), 'field' => $alias . '.last_password_change'),
  );
  $nonpending_query->orderByHeader($nonpending_header);
  $nonpending_user_data = $nonpending_query->execute();

  $rows = array();
  foreach ($nonpending_user_data as $nonpending_user) {
    $row = array();
    $row[] = l($nonpending_user->name, 'user/' . $nonpending_user->uid);

    if ($nonpending_user->last_force != '') {
      $last_force = format_date($nonpending_user->last_force, 'small');
    }
    elseif ($config->get('first_login_change', FALSE) && $nonpending_user->created > $force_password_change_installation_date) {
      $last_force = t('Their first login');
    }
    else {
      if (!empty($forced_uids) && isset($forced_uids[$nonpending_user->uid])) {
        $last_force = t('Their first login');
      }
      elseif ($nonpending_user->last_password_change != '') {
        $last_force = t('Their first login');
      }
      else {
        $last_force = t('Never');
      }
    }

    $row[] = $last_force;
    $row[] = ($nonpending_user->last_password_change != '') ? format_date($nonpending_user->last_password_change, 'small') : t('Never');
    $rows[] = $row;
  }

  if (!count($rows)) {
    $rows[] = array(array('data' => t('No users found'), 'colspan' => 3));
  }

  $variables['nonpending_users_table'] = theme('table', array('header' => $nonpending_header, 'rows' => $rows)) . theme('pager');

  // Single-role force form (pass role NAME).
  $elements = backdrop_get_form('force_password_change_single_role', $role_name);
  $variables['force_password_change_form'] = backdrop_render($elements);

  // Back link, depending on entry point.
  if (arg(6)) {
    if (arg(6) == 'settings') {
      $back_button = l(t('Back to settings page'), 'admin/config/people/force_password_change');
    }
    elseif (arg(6) == 'roles') {
      $back_button = l(t('Back to roles page'), 'admin/people/permissions/roles');
    }
  }
  else {
    $back_button = '';
  }
  $variables['back_button'] = $back_button;

  return theme('force_password_change_list', $variables);
}

/**
 * Form to force a password change on a single role (role NAME).
 */
function force_password_change_single_role($form, &$form_state, $role_name) {
  if (config_get('force_password_change.settings', 'login_or_init', 0)) {
    $description = t('Users who are not signed in will be required to change their password immediately upon login. Users who are currently signed in will be required to change their password upon their next page click, but after changing their password will be redirected back to the page they were attempting to access.');
  }
  else {
    $description = t('Users will be required to change their password upon their next login.');
  }
  $description .= '<br />' . t('Note: When you return to this page, this box will be unchecked. This is because this setting is a trigger, not a persistant state.');

  $form['force_password_change'] = array(
    '#type' => 'checkbox',
    '#title' => t('Force users in this role to change their password'),
    '#description' => $description,
    '#weight' => -1,
  );
  $form['role'] = array('#type' => 'value', '#value' => $role_name);

  $form['submit'] = array('#type' => 'submit', '#value' => t('Force Password Change'));
  return $form;
}

/**
 * Submit handler to force a password change on a single role (role NAME).
 */
function force_password_change_single_role_submit($form, &$form_state) {
  if (!empty($form_state['values']['force_password_change'])) {
    $role_name = $form_state['values']['role'];

    if ($role_name === 'authenticated') {
      // All users.
      force_password_change_force_users();
    }
    else {
      $uids = db_query('SELECT uid FROM {users_roles} WHERE role = :role', array(':role' => $role_name))->fetchCol();
      if (!empty($uids)) {
        force_password_change_force_users($uids);
      }
    }

    db_update('force_password_change_roles')
      ->fields(array('last_force' => REQUEST_TIME))
      ->condition('role', $role_name)
      ->execute();

    if (config_get('force_password_change.settings', 'login_or_init', 0)) {
      backdrop_set_message(t('Users in this role will be required to change their password on next login'));
    }
    else {
      backdrop_set_message(t('Users in this role will be required to immediately change their password'));
    }
  }
}

/**
 * Theme function for the details page for a particular role.
 */
function theme_force_password_change_list($variables) {
  $output = '<p><strong>' . t('Last forced password change for this role:') . '</strong> ' . $variables['last_change'] . '</p>';
  $output .= '<h3>' . t('Users with a pending password change') . '</h3>' . $variables['pending_users_table'];
  $output .= '<h3>' . t('Users without a pending password change') . '</h3>' . $variables['nonpending_users_table'];
  $output .= $variables['force_password_change_form'];
  $output .= '<p>' . $variables['back_button'] . '</p>';
  return $output;
}

/**
 * Theme function to render settings (adds per-role stats/links).
 */
function theme_force_password_change_settings($variables) {
  $form = $variables['form'];
  $output = backdrop_render($form['first_time_login_password_change']);

  foreach (element_children($form['roles']) as $role_name) {
    $form['roles'][$role_name]['#suffix'] =
      '<p>(' . t(
        'Users in role: !user_count | Users with pending forced password change: !pending_count | !details',
        array(
          '!user_count' => $form['stats']['#value'][$role_name]['user_count'],
          '!pending_count' => $form['stats']['#value'][$role_name]['pending_count'],
          '!details' => l(t('Details'), 'admin/config/people/force_password_change/list/' . $role_name . '/settings'),
        )
      ) . ')</p>';
  }

  $output .= backdrop_render($form['roles']);
  $output .= backdrop_render_children($form);
  return $output;
}

/**
 * Theme function for the expiry table (adds tabledrag).
 */
function theme_force_password_change_expiry($variables) {
  $form = $variables['form'];

  $header = array(t('Role'), t('Expire password after:'), t('Weight'));
  $rows = array();

  foreach (element_children($form) as $key) {
    $element = &$form[$key];
    $row = array();
    $row[] = backdrop_render($element['role']);
    $row[] = backdrop_render($element['time_quantity']) . backdrop_render($element['time_period']);
    $element['weight']['#attributes']['class'] = array('password-expiry-weight');
    $row[] = array('data' => backdrop_render($element['weight']), 'class' => array());
    $rows[] = array('data' => $row, 'class' => array('draggable'));
  }

  backdrop_add_tabledrag('password-expiry-table', 'order', 'sibling', 'password-expiry-weight');
  $output = theme('table', array('header' => $header, 'rows' => $rows, 'attributes' => array('id' => 'password-expiry-table'))) . backdrop_render_children($form);
  return $output;
}

/**
 * Theme function for the stats on user's account pages.
 */
function theme_force_password_change_stats($variables) {
  $items[] = t('User has a pending forced password change: !pending', array('!pending' => $variables['pending_change']));
  $items[] = t('User was last forced to change their password on: !last_force', array('!last_force' => $variables['last_force']));
  $items[] = t("User's password was last changed on: !last_change", array('!last_change' => $variables['last_change']));

  $password_stats = '<p><strong>' . t('Password Stats:') . '</strong></p>';
  $password_stats .= theme('item_list', array('items' => $items));
  return $password_stats;
}
