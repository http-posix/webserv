// Shared by all error pages: the "Go back" button.

// history.back() does nothing in a tab that was opened with target="_blank":
// that tab has no history. Then we go to the page the link was on,
// or to the start page if the browser did not tell us where we came from.
function goBack() {
  if (history.length > 1) {
    history.back();
  } else if (document.referrer) {
    location.href = document.referrer;
  } else {
    location.href = "/";
  }
}
