// Where each kind of user lands after signing in: administrators go straight to the admin panel.
export const homeFor = (user) => (user && user.role === 'Admin' ? '/admin' : user && user.role === 'Agent' ? '/agent' : '/');
export const isStaff = (user) => Boolean(user && (user.role === 'Agent' || user.role === 'Admin'));
export const isAdmin = (user) => Boolean(user && user.role === 'Admin');
