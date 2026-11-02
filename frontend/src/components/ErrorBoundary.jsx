import { Component } from 'react';

// Last line of defence: a rendering bug shows a friendly screen instead of a blank page.
// While developing (npm run dev) the real error and the component stack are shown on screen too.
export default class ErrorBoundary extends Component {
  constructor(props) {
    super(props);
    this.state = { error: null, info: null };
  }

  static getDerivedStateFromError(error) {
    return { error };
  }

  componentDidCatch(error, info) {
    console.error('UI error:', error, info?.componentStack);
    this.setState({ info });
  }

  render() {
    if (!this.state.error) return this.props.children;
    const dev = import.meta.env?.DEV;
    return (
      <div className="flex min-h-screen flex-col items-center justify-center gap-4 p-6 text-center">
        <h1 className="text-2xl">Something went wrong / حدث خطأ غير متوقع</h1>
        {dev && (
          <pre dir="ltr" className="max-h-80 w-full max-w-3xl overflow-auto rounded-xl bg-slate-900 p-4 text-start text-xs text-red-200">
            {String(this.state.error?.stack || this.state.error)}
            {this.state.info?.componentStack || ''}
          </pre>
        )}
        <button type="button" className="btn-primary" onClick={() => window.location.assign('/')}>
          Reload / إعادة التحميل
        </button>
      </div>
    );
  }
}
