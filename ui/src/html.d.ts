// The build gives a page as its text, for the tests.
declare module '*.html' {
  const text: string;
  export default text;
}
